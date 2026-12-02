#!/usr/bin/env python3
import json
import os
import shutil
import struct
import subprocess
import sys
from pathlib import Path

import fixtures as f
import scenarios
import seed
from server import API_DIR, CEAGLE, FAULTS, SCRATCH, Api, start_proxy

ROOT = Path(__file__).resolve().parent
APP = ROOT.parents[1]
NET = CEAGLE.parent / "networking"
ROM = os.environ.get("CEBOX_ROM", str(CEAGLE.parent / "ROM/rom_5.4.0034.rom"))
LWIP = NET / "lwip-ce/tests/common"
BUILD = ROOT / "build"
RESULTS = ROOT / "results"
BASE_STATE = BUILD / "base.cebox"
SERVER = "http://10.0.2.2:8092"
IDLE = "[$D40000] == $FE"
IDLE_ADDRESS = 0xD40000
NOT_IDLE = "00"
FRAMES_PER_SECOND = 60
KEY_FRAMES = 12
WAIT_FRAMES = 18000
INSTALL_FRAMES = 36000
READ_MAX = 4096
REAL_SIZE = 9
LIST_TOKEN = 0x5D
MATRIX_TOKEN = 0x5C
STRING_TOKEN = 0xAA
PICTURE_TOKEN = 0x60
IMAGE_TOKEN = 0x3C
SUBSCRIPTS = ["\u2081", "\u2082", "\u2083", "\u2084", "\u2085", "\u2086"]
TYPES = {"list": 0x01, "matrix": 0x02, "string": 0x04, "program": 0x05, "protected program": 0x06, "picture": 0x07,
         "appvar": 0x15, "image": 0x1A}
EXTENSIONS = {"program": "8xp", "protected program": "8xp", "appvar": "8xv", "list": "8xl", "matrix": "8xm",
              "string": "8xs", "picture": "8ci", "image": "8ca"}


class Cebox:
    def __init__(self):
        self.process = subprocess.Popen(["cebox", "serve"], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
        self.next_id = 0

    def call(self, command, **arguments):
        self.next_id += 1
        self.process.stdin.write(json.dumps({"id": self.next_id, "command": command, "arguments": arguments}) + "\n")
        self.process.stdin.flush()
        answer = json.loads(self.process.stdout.readline())
        if not answer.get("ok"):
            raise RuntimeError(f"cebox {command} failed: {answer.get('error')}")
        return answer["result"]

    def tap(self, key):
        self.call("key", key=key, down=True)
        self.call("write_memory", address=IDLE_ADDRESS, hex=NOT_IDLE)
        self.call("run", frames=KEY_FRAMES)
        self.call("key", key=key, down=False)
        self.call("run", frames=KEY_FRAMES)

    def idle(self, frames=WAIT_FRAMES):
        return self.call("run_until", condition=IDLE, frames=frames).get("stopped") == "condition"

    def wait_text(self, text, frames):
        return self.call("wait_for_text", text=text, frames=frames)["found"]

    def close(self):
        self.process.stdin.close()
        self.process.wait()


def build_app():
    subprocess.run(["make", "-C", str(APP)], check=True, capture_output=True)
    r = subprocess.run(["make", "-C", str(APP), "CEAGLE_TEST=1", f"SERVER={SERVER}", "OBJDIR=tests/cebox/build/obj",
                        "BINDIR=tests/cebox/build/bin"], capture_output=True, text=True)
    if r.returncode:
        sys.stderr.write(r.stdout[-3000:] + r.stderr[-3000:])
        raise SystemExit("build failed")


def build_api():
    binary = SCRATCH / "ceagle-api"
    subprocess.run(["go", "build", "-o", str(binary), "./cmd/api"], cwd=API_DIR, check=True)
    return binary


def reset_database():
    compose = ["docker", "compose", "exec", "-T", "postgres"]
    subprocess.run(compose + ["dropdb", "-U", "ceagle", "--if-exists", "ceagle_app"], cwd=API_DIR, check=True)
    subprocess.run(compose + ["createdb", "-U", "ceagle", "ceagle_app"], cwd=API_DIR, check=True)
    shutil.rmtree(SCRATCH / "storage", ignore_errors=True)
    (SCRATCH / "api.log").unlink(missing_ok=True)


def send(cebox, paths):
    archived = [str(p) for p in paths if f.raw_of(p)[3]]
    in_ram = [str(p) for p in paths if not f.raw_of(p)[3]]
    if archived:
        cebox.call("send_file", paths=archived, archive=True)
    if in_ram:
        cebox.call("send_file", paths=in_ram)


def build_base():
    cebox = Cebox()
    try:
        cebox.call("open", rom=ROM)
        lwip = [LWIP / n for n in ["lwIPINST.8xp", "lwip.8xv", "lwIPCERT.8xv"]] + sorted(LWIP.glob("LWIP.[0-9].8xv"))
        send(cebox, [BUILD / "bin/CEAGLE.8xp", LWIP / "clibs.8xg"] + lwip)
        cebox.call("launch", program="INSTALL")
        if not cebox.wait_text("Successfully installed", INSTALL_FRAMES):
            raise SystemExit("the lwIP-CE installer did not finish")
        for key in ["left", "enter", "clear", "clear"]:
            cebox.tap(key)
        cebox.call("launch", program="CEAGLE")
        if not cebox.wait_text("It is installed", INSTALL_FRAMES):
            raise SystemExit("the CEagle installer did not finish")
        cebox.tap("enter")
        cebox.tap("clear")
        cebox.call("save_state", path=str(BASE_STATE))
    finally:
        cebox.close()


def step(cebox, line, out, problems):
    kind, _, value = line.partition("|")
    if kind == "key":
        cebox.tap(value)
    elif kind == "press":
        cebox.call("press", keys=[value])
    elif kind == "delay":
        cebox.call("run", milliseconds=int(value))
    elif kind == "idle" and not cebox.idle():
        problems.append(f"CEagle was not waiting for a key at step {value}")
    elif kind == "shot":
        cebox.call("screenshot", path=str(out / f"{value}.png"))


def read(cebox, address, length):
    data = b""
    while len(data) < length:
        chunk = min(READ_MAX, length - len(data))
        data += bytes.fromhex(cebox.call("read_memory", address=address + len(data), length=chunk)["hex"])
    return data


def raw_length(var_type, prefix):
    count = int.from_bytes(prefix, "little")
    if var_type == TYPES["list"]:
        return 2 + count * REAL_SIZE
    if var_type == TYPES["matrix"]:
        return 2 + prefix[0] * prefix[1] * REAL_SIZE
    return 2 + count


def os_name(var_type, display):
    numbered = {TYPES["string"]: ("Str", STRING_TOKEN), TYPES["picture"]: ("Pic", PICTURE_TOKEN),
                TYPES["image"]: ("Image", IMAGE_TOKEN)}
    if var_type in numbered:
        prefix, token = numbered[var_type]
        return bytes([token, (int(display[len(prefix):]) - 1) % 10])
    if var_type == TYPES["matrix"]:
        return bytes([MATRIX_TOKEN, ord(display[1]) - ord("A")])
    if var_type == TYPES["list"]:
        if display[:1] == "L" and display[1:] in SUBSCRIPTS:
            return bytes([LIST_TOKEN, SUBSCRIPTS.index(display[1:])])
        return bytes([LIST_TOKEN]) + display.encode("ascii")[:7]
    return display.encode("ascii")[:8]


def save(cebox, out, names):
    listed = cebox.call("variables")["variables"]
    for name in names:
        stem = name.replace("\u029f", "")
        for variable in listed:
            have = variable["name"].replace("\u029f", "").replace("\u221f", "")
            if have not in (stem, stem[:-1]) or variable["type"] not in TYPES:
                continue
            var_type, address = TYPES[variable["type"]], int(variable["address"], 16)
            raw = read(cebox, address, raw_length(var_type, read(cebox, address, 2)))
            name_bytes = os_name(var_type, have)
            f.write(out, f"{have}.{EXTENSIONS[variable['type']]}", var_type, name_bytes, raw, variable["archived"])
            break


def run(scenario):
    out = RESULTS / scenario["name"]
    shutil.rmtree(out, ignore_errors=True)
    out.mkdir(parents=True)
    FAULTS.clear()
    FAULTS.update(scenario.get("faults", {}))
    extra = scenario.get("files", [])
    if isinstance(extra, str):
        extra = [p for p in sorted((RESULTS / extra).glob("*.8x*")) if p.stem != "CEATEST"]
    problems = []
    cebox = Cebox()
    try:
        cebox.call("open", state=str(BASE_STATE))
        if extra:
            send(cebox, extra)
        cebox.call("usb_attach", device="ethernet")
        for line in scenarios.start_app():
            step(cebox, line, out, problems)
        for index, line in enumerate(scenario["steps"]):
            step(cebox, line.replace("idle|", f"idle|{index}"), out, problems)
        cebox.call("run", frames=3 * FRAMES_PER_SECOND)
        save(cebox, out, scenario.get("save", []) + ["CEAGLEDB", "CEATEST"])
    finally:
        cebox.close()
    problems += scenario["check"](Checker(out))
    return problems


class Checker:
    def __init__(self, out):
        self.out = out

    def saved(self, name):
        stem = name.replace("ʟ", "")
        for path in self.out.glob("*.8*"):
            if path.stem.replace("ʟ", "") in (stem, stem[:-1]):
                return path
        return None

    def raw(self, name):
        path = self.saved(name)
        return f.raw_of(path) if path else None

    def same(self, name, fixture):
        got = self.raw(name)
        want = f.raw_of(fixture)
        if not got:
            return [f"{name} is missing"]
        return [] if got[0] == want[0] and got[2] == want[2] else [f"{name} differs from {Path(fixture).name}"]

    def archived(self, name, want):
        got = self.raw(name)
        return [] if got and got[3] == want else [f"{name} should be {'archived' if want else 'in RAM'}"]

    def missing(self, name):
        return [] if not self.saved(name) else [f"{name} should not exist"]

    def db(self):
        got = self.raw("CEAGLEDB")
        if not got:
            return {}
        data = got[2][2:]
        if data[:5] != b"CEDB\x01":
            raise AssertionError("CEAGLEDB has a bad header")
        projects, files = data[5], struct.unpack_from("<H", data, 6)[0]
        out, at = {}, 8
        order = []
        for _ in range(projects):
            slug = data[at:at + 33].split(b"\0")[0].decode()
            version = data[at + 33:at + 58].split(b"\0")[0].decode()
            flags, needs = data[at + 58], int.from_bytes(data[at + 59:at + 68], "little")
            out[slug] = {"version": version, "auto": bool(flags & 1), "needs": needs, "files": {}}
            order.append(slug)
            at += 68
        for _ in range(files):
            project, var_type = data[at], data[at + 1]
            name = data[at + 2:at + 10].rstrip(b"\0")
            out[order[project]]["files"][name] = (var_type, data[at + 10:at + 42].hex())
            at += 42
        for slug in out:
            out[slug]["needs"] = [order[i] for i in range(len(order)) if out[slug]["needs"] >> i & 1]
        return out


def main():
    names = sys.argv[1:]
    build_app()
    build_base()
    binary = build_api()
    if not os.environ.get("KEEP_DB"):
        reset_database()
    api = Api(binary)
    proxy = start_proxy()
    fx = seed.fixtures()
    failed = []
    try:
        seed.base(api, fx, binary)
        for scenario in scenarios.all(fx, RESULTS, BUILD):
            if names and scenario["name"] not in names:
                continue
            if "stage" in scenario:
                scenario["stage"](api, fx, binary)
                continue
            problems = run(scenario)
            for p in problems:
                print(f"FAIL {scenario['name']}: {p}")
            print(f"{'FAIL' if problems else 'PASS'} {scenario['name']}", flush=True)
            if problems:
                failed.append(scenario["name"])
    finally:
        proxy.shutdown()
        api.stop()
    print(f"{len(failed)} failed: {' '.join(failed)}" if failed else "all scenarios passed")
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
