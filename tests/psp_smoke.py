"""Execute linked PSP modules in Unicorn. All console and storage calls are virtual."""
from pathlib import Path
import struct
import subprocess
import sys
import unicorn as uc
from unicorn import mips_const as m

elf, image = map(Path, sys.argv[1:3])
raw = image.read_bytes()
assert raw[:4] == b"\x7fELF" and raw[24:28] == elf.read_bytes()[24:28]
symbols = subprocess.check_output(["psp-nm", str(elf)], text=True)
sym = {name: int(a, 16) for a, kind, name in
       (row.split() for row in symbols.splitlines() if len(row.split()) == 3)}
regs = [getattr(m, "UC_MIPS_REG_%d" % i) for i in range(32)]
EF = "ef0:/seplugins/"
MS = "ms0:" + EF[4:]
NAME = "SystemButtonRemapper"
PRX, INI, LOG = NAME+".prx", NAME+".ini", NAME+".log"
FW660, FW661 = 0x06060010, 0x06060110
PEEK, PULSE = 0xD4692E77, 0x5130DAE3
CALLS = {PEEK: 0x20000, PULSE: 0x20010}
RETURN = 0x30000
HOME, HOLD, VUP, VDOWN, SCREEN, NOTE = 0x10000, 0x20000, 0x100000, 0x200000, 0x400000, 0x800000
BASIC = b"START+SELECT=HOME\nVOLUP+VOLDOWN=NOTE\n"
DEBUG = b"logging=1\n" + BASIC
REST = [0]*10


class Run:
    def __init__(self, *, model=3, fw=FW660, mode=0x100, root=MS, loader=MS, files=None,
                 samples=(0, 9), error="", early=False, reject=False, patch=False, arg=None):
        self.files = dict(files if files is not None else {root+INI: BASIC})
        original = self.files.copy()
        self.io, self.pulses, self.lookup = [], [], []
        self.elapsed = self.index = self.position = 0
        self.entry = None
        self.intr = False
        cpu = uc.Uc(uc.UC_ARCH_MIPS, uc.UC_MODE_MIPS32 | uc.UC_MODE_LITTLE_ENDIAN)
        cpu.mem_map(0, 0x50000)
        phoff = struct.unpack_from("<I", raw, 28)[0]
        stride, count = struct.unpack_from("<HH", raw, 42)
        for i in range(count):
            kind, offset, addr, _, size = struct.unpack_from("<5I", raw, phoff+i*stride)
            if kind == 1:
                data = raw[offset:offset+size]
                if patch:
                    data = data.replace(b"ms0:", b"ef0:")
                cpu.mem_write(addr, data)

        # PSP module_info begins with the attributes and version (four bytes).
        assert bytes(cpu.mem_read(sym["module_info"]+4, 28)) == NAME.encode().ljust(28, b"\0")

        def string(addr):
            return bytes(cpu.mem_read(addr, 4200)).split(b"\0", 1)[0]

        def service(name, a, b, c, d):
            if self.intr:
                assert name in (PULSE, "sceKernelCpuResumeIntr"), name
            if name == "memset":
                cpu.mem_write(a, bytes([b & 255])*c)
                return a
            if name == "strcpy":
                cpu.mem_write(a, string(b)+b"\0")
                return a
            if name == "strchr":
                index = (string(a)+b"\0").find(bytes([b & 255]))
                return int(index >= 0)*(a+index)
            if name == "strcmp":
                return int(string(a) != string(b))
            if name == "sceKernelGetModel":
                return model
            if name == "sceKernelDevkitVersion":
                return fw
            if name in ("sceKernelInitKeyConfig", "sceKernelApplicationType"):
                return mode
            if name == "sceKernelCreateThread":
                assert string(a) == (NAME+"Poll").encode()
                if error == "create":
                    return -1
                self.entry = b
                self.stack = d
                return 42
            if name in ("sceKernelStartThread", "sceKernelWaitThreadEnd", "sceKernelDeleteThread"):
                assert a == 42
                if name == "sceKernelStartThread" and error == "start":
                    return -1
                if name == "sceKernelDeleteThread":
                    self.entry = None
                return 0
            if name == "sceKernelDelayThread":
                self.elapsed += a
                if early or self.index >= len(samples):
                    cpu.mem_write(sym["stopping"], struct.pack("<I", 1))
                return 0
            if name in ("sceIoGetstat", "sceIoOpen"):
                key = string(a).decode()
                self.io.append(key)
                assert self.elapsed >= 2000000
                if name == "sceIoGetstat":
                    if error == "stat" and key == EF+INI:
                        return -5
                    if key not in self.files:
                        return 0x80010002
                    attr = 16 if error == "directory" and key == root+INI else 0
                    size = len(self.files[key]) + int(error == "short")
                    cpu.mem_write(b, struct.pack("<IIQ", 0, attr, size)+bytes(72))
                    return 0
                if b & 2:
                    assert key == root+LOG and b & 0x200 and b & 0x100
                    return -1 if error == "write" else 4
                assert key == root+INI and b == 1, key
                return -1 if error == "open" else 3
            if name == "sceIoRead":
                assert a == 3
                if self.position and error == "read":
                    return -5
                data = self.files[root+INI][self.position:self.position+min(c, 17)]
                if data:
                    cpu.mem_write(b, data)
                self.position += len(data)
                return len(data)
            if name == "sceIoClose":
                return -5 if error == "close" and a == 3 else 0
            if name == "sceIoWrite":
                assert a == 4
                if error == "short_write":
                    c -= 1
                self.files[root+LOG] = self.files.get(root+LOG, b"")+bytes(cpu.mem_read(b, c))
                assert len(self.files[root+LOG]) <= 8192
                return c
            if name == "sctrlHENFindFunction":
                assert string(a) == b"sceController_Service" and string(b) == b"sceCtrl_driver"
                self.lookup.append(c)
                if error == "missing" and c == PULSE:
                    return 0
                return CALLS[PEEK] if error == "aliased" else CALLS[c]
            if name == PEEK:
                assert a == 0 and c == 1 and self.index < len(samples)
                value = samples[self.index]
                self.index += 1
                if value < 0:
                    return -5
                cpu.mem_write(b, struct.pack("<II", self.index*8000, value)+bytes(40))
                return 1
            if name == "sceKernelCpuSuspendIntr":
                self.intr = True
                return 37
            if name == "sceKernelCpuResumeIntr":
                assert self.intr and a == 37
                self.intr = False
                return 0
            if name == PULSE:
                assert self.intr and a == 3 and b == (c & 9) and d == 3
                self.pulses.append(c)
                return -1 if error == "pulse" else 0
            raise AssertionError(name)

        def hook(cpu, pc, size, name):
            ret = service(name, *(cpu.reg_read(regs[i]) for i in (4, 5, 6, 7)))
            cpu.reg_write(regs[2], ret & 0xffffffff)
            cpu.reg_write(m.UC_MIPS_REG_PC, cpu.reg_read(regs[31]))

        hooks = {a: name for name, a in sym.items() if name.startswith("sce") or
                 name in ("sctrlHENFindFunction", "strcpy", "strchr", "memset", "strcmp")}
        hooks.update({v: k for k, v in CALLS.items()})
        for addr, name in hooks.items():
            cpu.hook_add(uc.UC_HOOK_CODE, hook, name, begin=addr, end=addr)

        def run(addr, a=0, b=0):
            for r, value in [(4,a), (5,b), (28,sym["_gp"]), (29,0x48000), (31,RETURN)]:
                cpu.reg_write(regs[r], value)
            cpu.emu_start(addr, RETURN, count=1500000)
            assert cpu.reg_read(m.UC_MIPS_REG_PC) == RETURN
            return cpu.reg_read(regs[2])

        if arg is None:
            arg = (loader+PRX).encode()+b"\0" if loader else b""
        if arg:
            cpu.mem_write(0x10000, arg)
        result = run(sym["module_start"], len(arg), 0x10000 if arg else 0)
        assert not self.io and not self.lookup and not self.elapsed
        assert (result != 0) == reject, (result, model, loader)
        if reject:
            assert self.entry is None
            return
        assert self.entry == sym["poll_buttons"]
        cpu.mem_write(0x10000, b"?"*len(arg)+b"\0")
        sentinel = 0x48000 - self.stack
        cpu.mem_write(sentinel, b"GUARD")
        assert run(self.entry) == 0
        assert bytes(cpu.mem_read(sentinel,5)) == b"GUARD"
        assert not self.intr
        assert run(sym["module_stop"]) == 0 and self.entry is None
        assert {k:v for k,v in self.files.items() if k != root+LOG} == {
            k:v for k,v in original.items() if k != root+LOG}
        self.log = self.files.get(root+LOG, b"")


def check_profiles(stock):
    # Exercise the shipped examples with one shared combination and three
    # context-specific mappings. All storage and button samples are virtual.
    example = stock.replace(b'logging=2', b'logging=1')
    for action in (b'HOME + UP', b'L + R =', b'SCREEN =', b'NOTE ='):
        example = example.replace(b'# ' + action, action)
    modes = [
        (0x100, "XMB", [VUP, 1]),
        (0x200, "GAME", [VUP, 8, 1]),
        (0x300, "POPS", [VUP, 8, 1]),
    ]
    samples = [0]
    for pressed in (HOME | 0x10, 0x300, SCREEN, NOTE):
        samples += [pressed]*15 + REST
    for model in (0, 1, 2, 3, 4, 6, 8, 10):
        root = EF if model == 4 else MS
        for fw in (FW660, FW661):
            for mode, name, expected in modes:
                case = Run(model=model, fw=fw, mode=mode, root=root, loader=MS,
                           files={root+INI:example}, samples=samples)
                assert case.pulses == expected
                assert case.log.splitlines()[0] == (NAME+" 2.0.0-rc5 "+name).encode()
                assert set(case.io) == {root+INI, root+LOG}
    print("Sample ALL, VSH-only L+R and GAME/POPS one-button mappings passed on 8 model IDs x 2 firmware values")

    profile = (b"\xef\xbb\xbfmodel=2000\r\nlogging=1\r\n[ xmb ]\r\nL+R=SELECT\r\n"
               b"[game]\nSCREEN=START\nNOTE=SELECT\n[pops]\nSCREEN=SELECT\nNOTE=START\n"
               b"[all]\nUP+DOWN=HOME")
    for fw in (FW660, FW661):
        for mode, *_ in modes:
            case = Run(model=1, fw=fw, mode=mode, files={MS+INI:profile},
                       samples=samples+[0x50])
            assert case.pulses == {0x100:[1, HOME],0x200:[8,1, HOME],0x300:[1,8, HOME]}[mode]
        assert not Run(model=2,fw=fw,files={MS+INI:profile},samples=samples).lookup
        for reset in (-1, HOLD):
            sequence = [SCREEN]*15+[0]+[SCREEN]*16+[reset]+[SCREEN]*15+REST+[SCREEN]
            case = Run(model=1,fw=fw,mode=0x200,files={MS+INI:profile},samples=sequence)
            assert case.pulses == [8, 8]
        case = Run(model=1, fw=fw, mode=0x200, files={MS+INI:profile},
                   samples=[1]*380+[1|NOTE, 1, 1|SCREEN])
        assert case.pulses == [8] and b"still held SELECT" in case.log
        case = Run(model=1, fw=fw, mode=0x200, files={MS+INI:b"[GAME]\nNOTE=SELECT\nSELECT=START"},
                   samples=[0,NOTE]+[1]*18+REST+[1])
        assert case.pulses == [1,8]
    for loader in (MS, EF):
        # A Go internal profile with no matching scope is authoritative.
        case = Run(model=4,loader=loader,root=EF,mode=0x200,
                   files={EF+INI:b"logging=1\n[VSH]\nL+R=SELECT",MS+INI:DEBUG})
        assert not case.lookup and not case.log and MS+INI not in case.io
    for bad in (b"[GAME]\nNOTE=SELECT\n[ALL]\nNOTE+L=HOME", b"[POPS]\nNOTE=",
                b"[VSH]\nL+R=HOME\n[XMB]\nR+L=NOTE", b"[GAME] extra", b"[GAMES]"):
        case = Run(files={MS+INI:b"logging=1\nUP=VOLUP\n"+bad},samples=[0,16])
        assert not case.lookup and not case.log
    # The worst-case table still fits in the worker stack alongside a full INI.
    keys = "UP DOWN LEFT RIGHT CIRCLE CROSS SQUARE TRIANGLE L R SCREEN VOLUP VOLDOWN START SELECT NOTE".split()
    full = "".join(k+"=HOME\n" for k in keys)
    three = "".join("["+name+"]\n"+full for _,name,_ in modes).encode()
    case = Run(files={MS+INI:three.ljust(4096,b" ")},samples=[0,NOTE])
    assert case.pulses == [HOME]
    print("Mode reuse, Go precedence, 48 bindings, empty modes, conflicts, holds, release and echo passed")


def check_stuck_buttons():
    profile = b"model=all\nVOLUP + L = SELECT\nVOLUP + R = START\n"
    verbose = b"logging=1\n" + profile
    header = b"SystemButtonRemapper 2.0.0-rc5 XMB\r\n"
    selector, starter = VUP | 0x100, VUP | 0x200
    held, read = b"still held SELECT\r\n", b"controller read failed\r\n"
    sent = b"sent START\r\n"
    seq = [1]*380 + [selector|1, 1, starter|1] + [1]*15
    for fw in (FW660, FW661):
        def replay(data, samples, **kwargs):
            return Run(model=1, fw=fw, files={MS+INI:data}, samples=samples, **kwargs)

        # A dead SELECT reads as released. A held SELECT blocks only SELECT.
        case = replay(verbose, [0, selector] + REST + [starter])
        assert case.pulses == [1, 8] and case.log == header+b"sent SELECT\r\n"+sent
        case = replay(verbose, seq + [starter|1] + REST + [selector])
        assert case.pulses == [8, 8, 1] and case.log == header+held+sent*2+b"sent SELECT\r\n"
        case = replay(verbose, [8]*380 + [starter|8, 8, selector|8])
        assert case.pulses == [1] and case.log == header+b"still held START\r\nsent SELECT\r\n"
        case = replay(verbose, [VUP]*380 + [selector, VUP, starter])
        assert not case.pulses and case.log == header+b"still held VOLUP\r\n"
        # Losing a sample or unlocking with a held input needs a fresh release.
        for interruption in (-1, HOLD):
            case = replay(verbose, [0, selector, interruption] + [selector]*16 +
                          [0x100, starter|0x100] + REST + [selector])
            assert case.pulses == [1, 8, 1]
            assert case.log.count(read) == (interruption == -1)
        assert not replay(verbose, [0, 0x100, 0, 0x200]).pulses
        assert replay(verbose, [0, selector|starter] + [selector]*20 + [0, starter]).pulses == [8]
        assert replay(b"L+R=NOTE", [0x100, 0x200, 0x300, 0, 0x300]).pulses == [NOTE]
        assert replay(BASIC+b"L+R=NOTE", [0, 0x309]).pulses == [HOME|NOTE]
        assert replay(b"L+R+SQUARE=SCREEN", [0, 0x300, 0x8300]).pulses == [SCREEN]
    print("2000 on both firmware versions: held SELECT, START and VOLUP, release, shared inputs and recovery passed")
    # Faults are bounded. A quiet run does not even open the log.
    for mode in (b"", b"logging=2\n", b"logging=0\n"):
        cfg = mode + profile
        case = Run(files={MS+INI:cfg}, samples=[0]+[VUP]*400+[selector])
        assert case.pulses == [1] and MS+LOG not in case.io
        case = Run(files={MS+INI:cfg}, samples=seq + [-1]*40 + seq)
        assert case.pulses == [8, 8]
        if mode == b"logging=0\n":
            assert MS+LOG not in case.io and not case.log
        else:
            assert case.log == held + read
    for reset in (0, HOLD, -1):
        case = Run(files={MS+INI:verbose}, samples=[1]*200+[reset]+[1]*200)
        assert case.log == header + (read if reset < 0 else b"")
    case = Run(files={MS+INI:profile}, samples=[1]*374)
    assert not case.log
    case = Run(files={MS+INI:profile}, samples=[1]*375)
    assert case.log == held
    for mode in (b"", b"logging=1\n"):
        case = Run(files={MS+INI:mode+profile}, samples=([0, starter]+REST)*22, error="pulse")
        assert case.pulses == [8]*22 and case.log == (header if mode else b"")+b"failed START\r\n"
    assert Run(error="missing").log == b"disabled controller unavailable\r\n"
    assert not Run(files={MS+INI:b"logging=0\n"+profile},error="pulse",samples=seq).log
    case = Run(files={MS+INI:profile}, samples=[selector|starter|9]*380 + [-1]*20)
    assert len(set(case.log.splitlines())) == len(case.log.splitlines()) == 4
    for extra in (0, 1):
        before = b"x"*(8192-len(held)+extra)
        case = Run(files={MS+INI:profile,MS+LOG:before},samples=seq)
        assert case.pulses == [8] and case.log == (before if extra else before+held)
    for error in ("write","short_write"):
        case = Run(files={MS+INI:verbose}, samples=seq, error=error)
        assert case.pulses == [8] and case.io.count(MS+LOG) == 2
    for loader in (MS, EF):
        for root, other in ((MS, {}), (EF, {MS+INI:verbose})):
            case = Run(model=4, root=root, loader=loader, files={root+INI:profile, **other}, samples=seq)
            assert case.log == held and case.pulses == [8] and set(case.files) == {root+INI,root+LOG,*other}
    print("Quiet defaults, logging off, detailed diagnostics, duplicate suppression, storage errors, caps and Go routing passed")


def check():
    stock = Path(INI).read_bytes()
    assert [line for line in stock.splitlines() if line and not line.startswith(b"#")] == [
        b"model=all", b"logging=2", b"[ALL]", b"[VSH]", b"[GAME]", b"[POPS]"]
    check_profiles(stock)
    check_stuck_buttons()
    # The longest valid PRX path must leave room for the INI and log too.
    prefix = MS + "x" * (255-len(MS)-1-len(PRX)) + "/"
    case = Run(root=prefix, loader=prefix, files={prefix+INI:DEBUG})
    assert case.pulses == [HOME] and case.log.startswith((NAME+" 2.0.0-rc5 XMB").encode())
    assert set(case.files) == {prefix+INI, prefix+LOG}
    Run(loader=prefix[:-1]+"x/", reject=True)
    print("Module name, thread name and maximum PRX/INI/log paths passed")
    for model in (0, 1, 2, 3, 4, 6, 8, 10):
        for fw in (FW660, FW661):
            root = EF if model == 4 else MS
            for mode in (0x100, 0x200, 0x300):
                args = dict(root=root, loader=root, model=model, mode=mode, fw=fw)
                case = Run(**args, samples=[9, 0, 9, 9]+REST+[VUP | VDOWN])
                assert case.pulses == [HOME, NOTE] and not case.log
                blank = Run(**args, files={root+INI: stock})
                assert not blank.lookup and not blank.pulses and not blank.log
    print("8 model IDs x 2 firmware versions x XMB/GAME/POPS passed, blank release inert")
    for loader in (MS, EF):
        for mask in range(4):
            files = {path+INI: DEBUG for i,path in enumerate((EF,MS)) if mask & (1<<i)}
            target = EF if mask & 1 else MS
            if mask == 3:
                files[MS+INI] = b"L+R=NOTE"
            case = Run(root=target, model=4, loader=loader, files=files, patch=(loader==EF))
            if mask:
                assert case.pulses == [HOME] and b"sent HOME" in case.log
                assert case.log.startswith((NAME+" ").encode())
                assert set(case.files) == set(files)|{target+LOG}
                if mask & 1:
                    assert MS+INI not in case.io
            else:
                assert not case.lookup and not case.files
        for bad in (stock, b"", b"L+R=HOME\nbroken", b"x"*4097, b"START+SELECT=HOME\0"):
            case = Run(model=4, loader=loader, root=EF, files={EF+INI:bad,MS+INI:DEBUG})
            assert not case.lookup and MS+INI not in case.io
        for error in ("stat","directory","open","read","short","close"):
            case = Run(model=4, root=EF, loader=loader, files={MS+INI:DEBUG,EF+INI:DEBUG}, error=error)
            assert not case.lookup and not case.log and MS+INI not in case.io
    print("Both Go loader paths, missing/empty/card/internal/both configs, read failures and log placement passed")
    for args in [dict(model=m) for m in (-1, 5, 7, 9, 11)] + [
        dict(fw=0x06030910), dict(mode=0x110), dict(mode=0x400), dict(loader=EF),
        dict(loader="x:"), dict(loader=MS+"../"), dict(loader=MS+"A"*300),
        dict(error="start"),dict(error="create")]:
        Run(reject=True, **args)
    assert Run(loader="").pulses == [HOME]
    assert Run(early=True).io == []
    path = MS+"sub/"
    assert Run(root=path,loader=path,files={path+INI:BASIC}).pulses == [HOME]
    for error in ("missing","aliased"):
        case = Run(error=error, files={MS+INI:DEBUG})
        assert not case.pulses and b"disabled" in case.log
    case = Run(error="pulse",files={MS+INI:DEBUG},samples=[0]+[9]*40)
    assert case.pulses == [HOME] and b"failed HOME" in case.log
    assert Run(error="write",files={MS+INI:DEBUG}).pulses == [HOME]
    for size in (8189,8192,9000):
        case = Run(files={MS+INI:DEBUG,MS+LOG:b"x"*size})
        assert case.pulses == [HOME] and case.log == b"x"*size
    case = Run(samples=[0, HOLD|9, 9, 0, -1, 9, 0, 9]+[9]*18+[1,9]+REST+[9])
    assert case.pulses == [HOME, HOME, HOME]
    # Keep HOME down, including through the release and simulated volume echo.
    buttons = b"HOME + UP = VOLUP\nHOME + DOWN = VOLDOWN\nVOLUP + R = SCREEN\n"
    up, down = HOME | 0x10, HOME | 0x40
    seq = [0, HOME, up] + [HOME | VUP | 0x200]*12 + [HOME]*2 + [up]*32
    seq += [HOME] + [up]*12 + [HOME] + [down]*16
    case = Run(files={MS+INI:buttons},samples=seq)
    assert case.pulses == [VUP, VUP, VUP, VDOWN] and not case.log
    print("Held HOME, three Up taps then Down, no auto-repeat or echo chaining passed")
    assert not Run(files={MS+INI: b"model=street\n"+DEBUG}).lookup
    assert Run(model=10,files={MS+INI: b"model=street\n"+DEBUG}).pulses == [HOME]
    for out,bit in zip(("START","SELECT","SCREEN","NOTE","HOME","VOLUP","VOLDOWN"),
                       (8,1,SCREEN,NOTE,HOME,VUP,VDOWN)):
        case = Run(files={MS+INI: b"L+R="+out.encode()}, samples=[0,0x300])
        assert case.pulses == [bit] and not case.log
    print("All 7 outputs, masks, HOLD, read failure, thread lifecycle, invalid configurations and log cap passed")


if __name__ == "__main__":
    print("Testing",image,flush=True)
    check()
