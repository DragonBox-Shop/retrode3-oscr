"""Sanni-derived NES mapper register sequencing against a strict mocked bus.
Python 3.4-compatible test logic. No physical writes are permitted by default.
"""
import io
import json
import os
import shutil
import subprocess
import tempfile
import unittest
import zlib

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
HOST = os.path.join(ROOT, "build/migration/retrode3-cli-mock")
MODULE = os.path.join(ROOT, "build/migration/real-nes-fixture/nes.so")
MANIFEST = os.path.join(ROOT, "packaging/cores/nes.core")
PRODUCTION_MODULE = os.path.join(ROOT, "build/migration/real-nes-production-fixture/nes.so")


def fixture_rom(mapper, prg_kib, chr_kib):
    header = bytearray(16)
    header[:4] = b"NES\x1a"
    header[4] = prg_kib // 16
    header[5] = chr_kib // 8
    header[6] = (mapper & 15) << 4
    header[7] = mapper & 0xf0
    prg = bytearray((i * 7 + (i >> 8) * 11 + (i >> 13) * 33 + 13 +
                     ((i >> 21) * 79 if mapper in (63, 228) else 0)) & 255
                    for i in range(prg_kib * 1024))
    outer = mapper in (12, 37, 44, 45, 46, 47, 49, 52, 62, 115, 116, 126,
                       134, 176, 196, 225, 246, 248, 253, 255, 315, 331, 351, 366,
                       422, 534)
    chr_data = bytearray((i * 5 + (i >> 8) * 17 +
                          (i >> 10) * 41 + 9 + ((i >> 18) * 53 if outer else 0)) & 255
                         for i in range(chr_kib * 1024))
    return bytes(header + prg + chr_data)


class TestNesMapperBanks(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.available = os.path.join(self.temp.name, "available")
        self.enabled = os.path.join(self.temp.name, "enabled")
        os.mkdir(self.available)
        os.mkdir(self.enabled)
        shutil.copyfile(MODULE, os.path.join(self.available, "nes.so"))
        shutil.copyfile(MANIFEST, os.path.join(self.available, "nes.core"))
        os.symlink(os.path.join(self.available, "nes.so"),
                   os.path.join(self.enabled, "nes.so"))

    def tearDown(self):
        self.temp.cleanup()

    def run_cli(self, mapper, commands, extra=None):
        env = os.environ.copy()
        env["RETRODE_MOCK_NES_MAPPER"] = str(mapper)
        if extra:
            env.update(extra)
        args = [HOST, "--protocol", "ndjson-v1", "--interactive",
                "--available-dir", self.available,
                "--enabled-dir", self.enabled]
        process = subprocess.Popen(args, stdin=subprocess.PIPE,
                                   stdout=subprocess.PIPE,
                                   stderr=subprocess.PIPE, env=env)
        stdout, stderr = process.communicate(
            "".join(json.dumps(x) + "\n" for x in commands).encode("utf-8"))
        result = [json.loads(x) for x in stdout.decode("utf-8").splitlines()]
        self.assertEqual(process.returncode, 0,
                         stderr.decode("utf-8", "replace"))
        return result

    def cmd(self, mapper, prg, chr_size, name):
        return {"command": "read_rom", "core": "nes", "request_id": name,
                "output": os.path.join(self.temp.name, name + ".nes"),
                "mapper": mapper, "submapper": 0, "prg_kib": prg,
                "chr_kib": chr_size, "mirroring": "horizontal", "battery": 0}

    def v3_override(self, prg, chr_size):
        return {"version": 1, "schema_id": "nes-layout-v1",
                "mode": "override", "parameters": {
                    "mapper": 1, "submapper": 0, "prg_kib": prg,
                    "chr_kib": chr_size, "mirroring": "horizontal",
                    "battery": False}}

    def test_hardware_blocked_mapper29_and_74_never_write(self):
        shutil.copyfile(PRODUCTION_MODULE, os.path.join(self.available, "nes.so"))
        for mapper, p, c, battery, crc, reason in (
                (29, 128, 0, False, "98D60CF2", "EXP0"),
                (74, 512, 256, True, "054BD3E9", "CHR-RAM")):
            name = "blocked-%d" % mapper
            log = os.path.join(self.temp.name, name + ".writes")
            env = {"RETRODE_MOCK_NES_BLOCKED_PROBE": "1",
                   "RETRODE_MOCK_NES_WRITELOG": log}
            info = self.run_cli(mapper, [{"command": "probe", "core": "nes",
                                        "request_id": name}], env)[-1]
            self.assertEqual(info["event"], "probe_result", info)
            matches = [x for x in info["candidates"] if x["mapper"] == mapper
                       and x["payload_crc32_expected"] == crc]
            self.assertEqual(len(matches), 1, info)
            candidate = matches[0]
            self.assertFalse(candidate["read_supported"])
            self.assertIn(reason, candidate["reason"])
            self.assertTrue(info["selection_required"])
            layouts = [x for x in info["read_layouts"]
                       if x["id"] == candidate["layout_id"]]
            self.assertEqual(len(layouts), 1, info)
            self.assertFalse(layouts[0]["read_supported"])
            self.assertIn(reason, layouts[0]["reason"])
            self.assertFalse(os.path.exists(log))
            override = self.v3_override(p, c)
            override["parameters"].update(mapper=mapper, battery=battery)
            for mode, fields in (("auto", {}),
                                 ("candidate", {"candidate_id": candidate["id"]}),
                                 ("layout", {"layout_id": candidate["layout_id"]}),
                                 ("override", {"parameters": override["parameters"]})):
                output = os.path.join(self.temp.name, name + "-" + mode + ".nes")
                selection = {"version": 1, "schema_id": "nes-layout-v1", "mode": mode}
                selection.update(fields)
                job = {"command": "read_rom", "core": "nes", "request_id": name + mode,
                       "output": output, "selection": selection}
                result = self.run_cli(mapper, [job], env)[-1]
                self.assertEqual(result["event"], "error", result)
                self.assertFalse(os.path.exists(output))
                self.assertFalse(os.path.exists(log))
            job = self.cmd(mapper, p, c, name + "-legacy")
            job["battery"] = int(battery)
            result = self.run_cli(mapper, [job], env)[-1]
            self.assertEqual(result["event"], "error", result)
            self.assertFalse(os.path.exists(job["output"]))
            self.assertFalse(os.path.exists(log))

    def test_waixing_vrc4_rom_overlay(self):
        shutil.copyfile(PRODUCTION_MODULE, os.path.join(self.available, "nes.so"))
        for mapper, c, fix in ((252, 128, [211,208,212,98]),
                               (253, 512, [159,109,57,147])):
            selection = self.v3_override(256, c)
            selection["parameters"].update(mapper=mapper, battery=True)
            expected = bytearray(fixture_rom(mapper, 256, c))
            expected[-4:] = bytes(bytearray(fix))
            output = os.path.join(self.temp.name, "waixing-%d.nes" % mapper)
            log = output + ".writes"
            env = {"RETRODE_MOCK_NES_PRG_KIB": "256",
                   "RETRODE_MOCK_NES_CHR_KIB": str(c),
                   "RETRODE_MOCK_NES_WAIXING_CRC": "1",
                   "RETRODE_MOCK_NES_OVERLAY_LATE": "1",
                   "RETRODE_MOCK_NES_WRITELOG": log}
            events = self.run_cli(mapper, [{"command": "probe", "core": "nes",
                                           "request_id": "probe"}], env)
            self.assertEqual(events[-1]["event"], "probe_result", events)
            self.assertFalse(os.path.exists(log))
            job = {"command": "read_rom", "core": "nes", "request_id": "read",
                   "output": output, "selection": selection}
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "result", events)
            self.assertTrue(events[-1]["verified"])
            with io.open(output, "rb") as handle:
                self.assertEqual(handle.read()[16:], bytes(expected[16:]))
            with io.open(log, "r", encoding="utf-8") as handle:
                writes = [tuple(int(v) for v in line.split()) for line in handle]
            self.assertEqual(writes[:32], [(0xa010, i, 10) for i in range(32)])
            self.assertTrue(all(addr in (0xa010, 0xb000, 0xb004) and mode == 10
                                or mapper == 253 and addr == 0 and mode == 11
                                for addr, value, mode in writes))
            self.assertEqual(sum(mode == 11 for addr, value, mode in writes),
                             5 if mapper == 253 else 0)
            os.unlink(log)
            selection["parameters"]["battery"] = False
            job["output"] += ".battery"
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "error", events)
            self.assertFalse(os.path.exists(log))
            selection["parameters"]["battery"] = True
            job["output"] += ".crc"
            bad = dict(env)
            del bad["RETRODE_MOCK_NES_WAIXING_CRC"]
            events = self.run_cli(mapper, [job], bad)
            self.assertEqual(events[-1]["event"], "error", events)
            self.assertFalse(os.path.exists(job["output"]))
            if mapper == 253:
                job["output"] += ".fixed"
                events = self.run_cli(mapper, [job],
                                      dict(env, RETRODE_MOCK_NES_FIXED_OVERLAY="1"))
                self.assertEqual(events[-1]["event"], "error", events)
                self.assertFalse(os.path.exists(job["output"]))

    def test_reset60_canonical_crc_and_missing_reset(self):
        shutil.copyfile(PRODUCTION_MODULE, os.path.join(self.available, "nes.so"))
        selection = self.v3_override(64, 32)
        selection["parameters"]["mapper"] = 60
        expected = bytearray(fixture_rom(60, 64, 32))
        expected[-4:] = bytes(bytearray([225,154,19,126]))
        for start in range(4):
            name = "reset60-%d" % start
            output = os.path.join(self.temp.name, name + ".nes")
            writes = output + ".writes"
            resets = output + ".resets"
            env = {"RETRODE_MOCK_NES_PRG_KIB": "64",
                   "RETRODE_MOCK_NES_CHR_KIB": "32",
                   "RETRODE_MOCK_NES_RESET_START": str(start),
                   "RETRODE_MOCK_NES_RESET_CATALOG_CRC": "1",
                   "RETRODE_MOCK_NES_WRITELOG": writes,
                   "RETRODE_MOCK_NES_RESETLOG": resets}
            events = self.run_cli(60, [{"command": "probe", "core": "nes",
                                        "request_id": name + "-probe"}], env)
            self.assertEqual(events[-1]["event"], "probe_result", events)
            self.assertFalse(os.path.exists(writes))
            self.assertFalse(os.path.exists(resets))
            job = {"command": "read_rom", "core": "nes", "request_id": name,
                   "output": output, "selection": selection}
            events = self.run_cli(60, [job], env)
            self.assertEqual(events[-1]["event"], "result", events)
            with io.open(output, "rb") as handle:
                self.assertEqual(handle.read()[16:], bytes(expected[16:]))
            self.assertFalse(os.path.exists(writes))
            with io.open(resets, "r", encoding="utf-8") as handle:
                states = [int(line.split()[1]) for line in handle]
            self.assertEqual(states, [(start + i) % 4 for i in range(1, 9)])
        for flag in ("RETRODE_MOCK_NES_RESET_UNAVAILABLE",
                     "RETRODE_MOCK_NES_RESET_STUCK"):
            job["output"] = output + flag
            events = self.run_cli(60, [job], dict(env, **{flag: "1"}))
            self.assertEqual(events[-1]["event"], "error", events)
            self.assertFalse(os.path.exists(job["output"]))

    def test_reset233_two_chips_and_signature_guard(self):
        shutil.copyfile(PRODUCTION_MODULE, os.path.join(self.available, "nes.so"))
        selection = self.v3_override(1024, 0)
        selection["parameters"]["mapper"] = 233
        expected = bytearray(fixture_rom(233, 1024, 0))
        expected[17] = 0
        expected[16 + 512 * 1024 + 1] = 0xef
        for start in (0, 1):
            name = "reset233-%d" % start
            output = os.path.join(self.temp.name, name + ".nes")
            resets = output + ".resets"
            env = {"RETRODE_MOCK_NES_PRG_KIB": "1024",
                   "RETRODE_MOCK_NES_CHR_KIB": "0",
                   "RETRODE_MOCK_NES_RESET_START": str(start),
                   "RETRODE_MOCK_NES_RESETLOG": resets}
            job = {"command": "read_rom", "core": "nes", "request_id": name,
                   "output": output, "selection": selection}
            events = self.run_cli(233, [job], env)
            self.assertEqual(events[-1]["event"], "result", events)
            with io.open(output, "rb") as handle:
                self.assertEqual(handle.read()[16:], bytes(expected[16:]))
            with io.open(resets, "r", encoding="utf-8") as handle:
                states = [int(line.split()[1]) for line in handle]
            self.assertEqual(states, [0, 1, 0] if start else [1, 0])
        job["output"] += ".blocked"
        events = self.run_cli(233, [job],
                              dict(env, RETRODE_MOCK_NES_RESET_BAD_SIGNATURE="1"))
        self.assertEqual(events[-1]["event"], "error", events)
        self.assertFalse(os.path.exists(job["output"]))

    def test_v3_rad_racer_pal_is_not_highway_star_japan(self):
        # Actual PAL PRG CRC 654F4E90 from NES-SGROM and real hardware.
        # First 512 bytes intentionally have Sanni's Highway Star CRC.
        env = {"RETRODE_MOCK_NES_PRG_KIB": "128",
               "RETRODE_MOCK_NES_CHR_KIB": "0",
               "RETRODE_MOCK_NES_RAD_RACER_REF": "1"}
        log = os.path.join(self.temp.name, "rad-racer-probe-writes")
        probe = {"command": "probe", "core": "nes", "request_id": "rad-probe"}
        events = self.run_cli(1, [probe],
                              dict(env, RETRODE_MOCK_NES_WRITELOG=log))
        info = events[-1]
        self.assertEqual(info["event"], "probe_result", events)
        self.assertEqual(info["probe_fingerprints"]["cpu_8000_crc32"],
                         "402629F3")
        self.assertFalse(os.path.exists(log), "probe wrote mapper registers")
        candidates = info["candidates"]
        jp = [c for c in candidates if c["title"] ==
              "Highway Star (Japan) (Famicom 3D System)"]
        eu = [c for c in candidates if c["title"] == "Rad Racer (Europe)"]
        self.assertEqual(len(jp), 1)
        self.assertEqual(len(eu), 1)
        self.assertEqual(jp[0]["layout_id"], eu[0]["layout_id"])
        # Complete database reveals pirate boards sharing the same PRG
        # fingerprint. Do not silently auto-select MMC1 over other mappers.
        self.assertEqual(info["ambiguity"], "layouts")
        self.assertTrue(info["selection_required"])
        self.assertTrue({312, 418}.issubset({c["mapper"] for c in candidates}))
        self.assertTrue(all(c["read_supported"] for c in (jp[0], eu[0])))
        self.assertEqual(info["title"], "NES cartridge")

        job = {"command": "read_rom", "core": "nes",
               "request_id": "rad-pal", "output":
               os.path.join(self.temp.name, "rad-racer-eu.nes"),
               "selection": {"version": 1, "schema_id": "nes-layout-v1",
                             "mode": "layout", "layout_id": eu[0]["layout_id"]}}
        auto = dict(job, output=os.path.join(self.temp.name, "rad-ambiguous.nes"),
                    selection={"version": 1, "schema_id": "nes-layout-v1", "mode": "auto"})
        events = self.run_cli(1, [auto], dict(env, RETRODE_MOCK_NES_WRITELOG=log))
        self.assertEqual(events[-1]["event"], "error", events)
        self.assertFalse(os.path.exists(log))
        events = self.run_cli(1, [job], env)
        result = events[-1]
        self.assertEqual(result["event"], "result", events)
        self.assertTrue(result["verified"], events)
        self.assertEqual(result["identity"]["title"], "Rad Racer (Europe)")
        self.assertEqual(result["verification"]["actual"], "654F4E90")
        self.assertEqual(result["bytes_written"], 131088)
        with io.open(job["output"], "rb") as handle:
            data = handle.read()
        self.assertEqual(zlib.crc32(data[16:]) & 0xffffffff, 0x654F4E90)
        self.assertEqual(data[12], 1)  # PAL region bit in NES 2.0

        # Explicitly picking the misleading JP candidate must be reported
        # as a mismatched identity, not silently considered verified.
        mismatch = dict(job, request_id="rad-jp-wrong",
                        output=os.path.join(self.temp.name, "rad-wrong.nes"),
                        selection={"version": 1, "schema_id": "nes-layout-v1",
                                   "mode": "candidate", "candidate_id": jp[0]["id"]})
        events = self.run_cli(1, [mismatch], env)
        self.assertEqual(events[-1]["verification"]["status"], "mismatch")
        self.assertFalse(events[-1]["verified"])
        self.assertEqual(events[-1]["identity"]["title"], "Rad Racer (Europe)")
        self.assertEqual(events[-1]["verification"]["expected"], "02589598")

    def test_v3_mario_and_yoshi_europe_detects_and_verifies_auto(self):
        # Five identical live $8000/$E000 CRCs plus an actual PRG+CHR dump
        # prove the cartridge is readable and establish stable fingerprints.
        # Synthetic ROM bytes reproduce the two probe CRCs and total CRC.
        env = {"RETRODE_MOCK_NES_PRG_KIB": "128",
               "RETRODE_MOCK_NES_CHR_KIB": "32",
               "RETRODE_MOCK_NES_MARIO_YOSHI_EU": "1"}
        probe = {"command": "probe", "core": "nes", "request_id": "yoshi-probe"}
        read_log = os.path.join(self.temp.name, "yoshi-probe-writes")
        events = self.run_cli(1, [probe],
                              dict(env, RETRODE_MOCK_NES_WRITELOG=read_log))
        self.assertEqual(events[-1]["event"], "probe_result", events)
        info = events[-1]
        self.assertEqual(info["probe_fingerprints"]["cpu_8000_crc32"],
                         "29D1D575")
        self.assertEqual(info["probe_fingerprints"]["cpu_e000_crc32"],
                         "9A78A49D")
        self.assertFalse(os.path.exists(read_log),
                         "Fast-probe must never change MMC1 registers")
        self.assertEqual(info["identification_status"], "unique", events)
        self.assertEqual(info["mapping"], "mmc1")
        self.assertFalse(info["selection_required"])
        self.assertEqual(info["ambiguity"], "none")
        self.assertEqual(len(info["candidates"]), 1)
        candidate = info["candidates"][0]
        self.assertEqual(candidate["title"], "Mario & Yoshi (Europe)")
        self.assertTrue(candidate["read_supported"])
        self.assertEqual(candidate["layout_id"], "m1-128-32")
        self.assertEqual(candidate["payload_crc32_expected"], "836685C4")
        self.assertEqual(len(info["read_layouts"]), 1)
        self.assertEqual(info["read_layouts"][0]["id"], "m1-128-32")
        self.assertEqual(info["size_bytes"], 163856)
        job = {"command": "read_rom", "core": "nes",
               "request_id": "yoshi-eu",
               "output": os.path.join(self.temp.name, "mario-yoshi.nes"),
               "selection": {"version": 1, "schema_id": "nes-layout-v1",
                             "mode": "auto"}}
        events = self.run_cli(1, [job], env)
        result = events[-1]
        self.assertEqual(result["event"], "result", events)
        self.assertTrue(result["verified"], events)
        self.assertEqual(result["identity"]["title"], "Mario & Yoshi (Europe)")
        self.assertEqual(result["identity"]["matched_candidate_id"],
                         candidate["id"])
        self.assertEqual(result["verification"]["actual"], "836685C4")
        self.assertEqual(result["read_configuration"]["mapper"], 1)
        self.assertEqual(result["read_configuration"]["prg_kib"], 128)
        self.assertEqual(result["read_configuration"]["chr_kib"], 32)
        self.assertEqual(result["bytes_written"], 163856)
        with io.open(job["output"], "rb") as handle:
            data = handle.read()
        self.assertEqual(data[12], 1)  # PAL
        self.assertEqual(zlib.crc32(data[16:]) & 0xffffffff, 0x836685C4)

    def test_v3_mario_and_yoshi_manual_override_still_verifies(self):
        env = {"RETRODE_MOCK_NES_PRG_KIB": "128",
               "RETRODE_MOCK_NES_CHR_KIB": "32",
               "RETRODE_MOCK_NES_MARIO_YOSHI_EU": "1"}
        job = {"command": "read_rom", "core": "nes",
               "request_id": "yoshi-manual",
               "output": os.path.join(self.temp.name, "mario-yoshi-manual.nes"),
               "selection": self.v3_override(128, 32)}
        events = self.run_cli(1, [job], env)
        self.assertEqual(events[-1]["event"], "result", events)
        self.assertTrue(events[-1]["verified"], events)
        self.assertEqual(events[-1]["verification"]["actual"], "836685C4")

    def test_v3_faxanadu_europe_known_crc_without_probe_match(self):
        env = {"RETRODE_MOCK_NES_PRG_KIB": "256",
               "RETRODE_MOCK_NES_CHR_KIB": "0",
               "RETRODE_MOCK_NES_FAXANADU_EU": "1"}
        probe = {"command": "probe", "core": "nes", "request_id": "fax-probe"}
        events = self.run_cli(1, [probe], env)
        self.assertEqual(events[-1]["event"], "probe_result", events)
        self.assertIn("probe_fingerprints", events[-1])
        self.assertEqual(events[-1]["identification_status"], "unknown")
        job = {"command": "read_rom", "core": "nes",
               "request_id": "fax-eu",
               "output": os.path.join(self.temp.name, "faxanadu.nes"),
               "selection": self.v3_override(256, 0)}
        events = self.run_cli(1, [job], env)
        result = events[-1]
        self.assertEqual(result["event"], "result", events)
        self.assertTrue(result["verified"], events)
        self.assertEqual(result["identity"]["title"], "Faxanadu (Europe)")
        self.assertEqual(result["verification"]["actual"], "76C161E3")
        self.assertEqual(result["bytes_written"], 262160)
        with io.open(job["output"], "rb") as handle:
            data = handle.read()
        self.assertEqual(zlib.crc32(data[16:]) & 0xffffffff, 0x76C161E3)

    def test_mmc1_in_regular_production_core_no_lab_switch(self):
        # This .so is compiled WITHOUT RETRODE3_TESTING, MMC1_LAB or
        # any experimental mapper-writes build flags.
        shutil.copyfile(PRODUCTION_MODULE, os.path.join(self.available, "nes.so"))
        job = self.cmd(1, 128, 32, "normal-core-mmc1")
        events = self.run_cli(1, [job], {
            "RETRODE_MOCK_NES_PRG_KIB": "128",
            "RETRODE_MOCK_NES_CHR_KIB": "32"})
        self.assertEqual(events[-1]["event"], "result", events)
        self.assertEqual(events[-1]["layout_id"], "m1-128-32")
        with io.open(job["output"], "rb") as handle:
            self.assertEqual(handle.read(), fixture_rom(1, 128, 32))

        # The regular development binary also supports all four new
        # mappers through v3; the same bank/CRC tests use it below.
        cap = self.run_cli(2, [{"command": "get_capabilities", "core": "nes",
                               "request_id": "cap"}])[-1]
        self.assertEqual(cap["event"], "capabilities")
        schema = cap["selection_schema"]
        field = next(f for f in schema["fields"] if f["id"] == "mapper")
        self.assertEqual(set(v["value"] for v in field["values"]
                             if v["read_supported"]), {0, 1, 2, 3, 4, 5, 7, 9, 10, 11, 12, 13, 15, 16, 18, 19, 21, 22, 23, 24, 25, 26, 27, 28, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 52, 55, 56, 57, 58, 59, 60, 61, 62, 63, 64, 65, 66, 67, 68, 69, 70, 71, 72, 73, 75, 76, 77, 78, 79, 80, 82, 85, 86, 87, 88, 89, 90, 91, 92, 93, 94, 95, 96, 97, 104, 105, 107, 111, 112, 113, 114, 115, 116, 117, 118, 119, 120, 122, 125, 126, 134, 140, 142, 144, 146, 148, 152, 153, 154, 155, 157, 158, 159, 162, 163, 165, 168, 174, 175, 176, 177, 178, 180, 182, 184, 185, 189, 195, 196, 200, 201, 202, 203, 206, 207, 209, 210, 211, 212, 213, 214, 221, 224, 225, 226, 227, 228, 229, 232, 233, 235, 236, 237, 240, 241, 242, 245, 246, 248, 252, 253, 255, 261, 268, 272, 286, 288, 289, 290, 312, 314, 315, 319, 331, 332, 351, 366, 380, 396, 399, 422, 446, 470, 519, 532, 534, 552})

    def test_bank_order_and_crc_for_mappers_2_3_4_7(self):
        shutil.copyfile(PRODUCTION_MODULE, os.path.join(self.available, "nes.so"))
        for mapper, p, c in ((2, 64, 0), (3, 32, 32),
                             (4, 128, 64), (7, 128, 0)):
            job = self.cmd(mapper, p, c, "mapper-%s" % mapper)
            write_log = os.path.join(self.temp.name, "writes-%s" % mapper)
            events = self.run_cli(mapper, [job],
                                  {"RETRODE_MOCK_NES_WRITELOG": write_log})
            result = events[-1]
            self.assertEqual(result["event"], "result", (mapper, events))
            self.assertFalse(result["verified"])
            self.assertEqual(result["layout_id"], "m%s-%s-%s" % (mapper, p, c))
            with io.open(job["output"], "rb") as handle:
                actual = handle.read()
            self.assertEqual(actual, fixture_rom(mapper, p, c))
            self.assertEqual(result["crc32"],
                             "%08X" % (zlib.crc32(actual) & 0xffffffff))
            self.assertEqual(result["payload_crc32"],
                             "%08X" % (zlib.crc32(actual[16:]) & 0xffffffff))
            with io.open(write_log, "r", encoding="utf-8") as handle:
                writes = [tuple(int(v) for v in line.split())
                          for line in handle if line.strip()]
            self.assertTrue(writes)
            self.assertTrue(all(addr >= 0x8000 and mode == 10
                                for addr, value, mode in writes))
            self.assertFalse(any(addr in (0xa001, 0x6000)
                                 for addr, value, mode in writes))
            if mapper == 2:
                self.assertEqual(len(writes), 4)
                self.assertTrue(all(0xc000 <= addr <= 0xffff
                                    for addr, value, mode in writes))
            if mapper == 3:
                self.assertEqual(len(writes), 4)
            if mapper == 4:
                self.assertEqual(len(writes), 2 * (p // 8 + c))
            if mapper == 7:
                self.assertEqual(len(writes), p // 32)

    def test_v3_new_mapper_overrides(self):
        shutil.copyfile(PRODUCTION_MODULE, os.path.join(self.available, "nes.so"))
        for mapper, p, c in ((2, 64, 0), (3, 32, 32),
                             (4, 128, 64), (7, 128, 0)):
            selection = self.v3_override(p, c)
            selection["parameters"]["mapper"] = mapper
            output = os.path.join(self.temp.name, "v3-m%s.nes" % mapper)
            events = self.run_cli(mapper, [{"command": "read_rom", "core": "nes",
                 "request_id": "v3-m%s" % mapper, "output": output,
                 "selection": selection}])
            self.assertEqual(events[-1]["event"], "result", events)
            self.assertFalse(events[-1]["verified"])
            with io.open(output, "rb") as handle:
                self.assertEqual(handle.read(), fixture_rom(mapper, p, c))

    def test_generated_latch_and_dxrom_families(self):
        # The production build runs ORIGINAL generated bank loops.
        shutil.copyfile(PRODUCTION_MODULE, os.path.join(self.available, "nes.so"))
        for mapper, p, c, expected_writes in (
                (11, 128, 32, 8), (13, 32, 0, 0),
                (66, 128, 32, 8), (71, 128, 0, 8),
                (206, 128, 64, 160), (206, 32, 32, 64)):
            name = "generated-%d-%d" % (mapper, p)
            selection = self.v3_override(p, c)
            selection["parameters"]["mapper"] = mapper
            output = os.path.join(self.temp.name, name + ".nes")
            log = os.path.join(self.temp.name, name + ".writes")
            env = {"RETRODE_MOCK_NES_PRG_KIB": str(p),
                   "RETRODE_MOCK_NES_CHR_KIB": str(c),
                   "RETRODE_MOCK_NES_WRITELOG": log}
            events = self.run_cli(mapper, [{"command": "probe", "core": "nes",
                                           "request_id": name + "-probe"}], env)
            self.assertEqual(events[-1]["event"], "probe_result", events)
            self.assertFalse(os.path.exists(log))
            events = self.run_cli(mapper, [{"command": "read_rom", "core": "nes",
                "request_id": name, "output": output, "selection": selection}], env)
            self.assertEqual(events[-1]["event"], "result", (mapper, events))
            with io.open(output, "rb") as handle:
                self.assertEqual(handle.read(), fixture_rom(mapper, p, c))
            if expected_writes:
                with io.open(log, "r", encoding="utf-8") as handle:
                    writes = [tuple(int(v) for v in line.split()) for line in handle]
                self.assertEqual(len(writes), expected_writes, (mapper, writes))
                self.assertTrue(all(addr >= 0x8000 and addr != 0xa001 and mode == 10
                                    for addr, value, mode in writes))
            else:
                self.assertFalse(os.path.exists(log))

    def test_reviewed_register_families(self):
        shutil.copyfile(PRODUCTION_MODULE, os.path.join(self.available, "nes.so"))
        for mapper, p, c in ((9, 128, 128), (10, 256, 128),
                             (64, 128, 256), (69, 256, 256),
                             (76, 128, 128), (88, 128, 128),
                             (95, 128, 32), (118, 256, 128),
                             (119, 128, 64), (154, 128, 128),
                             (158, 128, 128),
                             (18, 128, 256),
                             (22, 128, 128),
                             (24, 256, 256),
                             (26, 256, 128),
                             (32, 256, 128),
                             (33, 256, 256),
                             (48, 256, 256),
                             (65, 256, 256),
                             (68, 128, 256),
                             (112, 256, 256),
                             (117, 256, 256),
                             (70, 128, 128),
                             (89, 128, 128),
                             (152, 128, 128),
                             (180, 128, 0),
                             (241, 512, 0)):
            name = "family-%d" % mapper
            selection = self.v3_override(p, c)
            selection["parameters"]["mapper"] = mapper
            output = os.path.join(self.temp.name, name + ".nes")
            log = os.path.join(self.temp.name, name + ".writes")
            env = {"RETRODE_MOCK_NES_PRG_KIB": str(p),
                   "RETRODE_MOCK_NES_CHR_KIB": str(c),
                   "RETRODE_MOCK_NES_WRITELOG": log}
            events = self.run_cli(mapper, [{"command": "probe", "core": "nes",
                                           "request_id": name + "-probe"}], env)
            self.assertEqual(events[-1]["event"], "probe_result", events)
            self.assertFalse(os.path.exists(log))
            job = {"command": "read_rom", "core": "nes", "request_id": name,
                   "output": output, "selection": selection}
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "result", (mapper, events))
            with io.open(output, "rb") as handle:
                actual = handle.read()
            expected = fixture_rom(mapper, p, c)
            self.assertEqual(actual[16:], expected[16:], mapper)
            if mapper == 119:
                self.assertEqual(actual[7] & 12, 8)
                self.assertEqual(actual[11], 7)
            else:
                self.assertEqual(actual[:16], expected[:16], mapper)
            with io.open(log, "r", encoding="utf-8") as handle:
                writes = [tuple(int(v) for v in line.split()) for line in handle]
            self.assertTrue(writes)
            self.assertTrue(all(addr >= 0x8000 and mode == 10 and
                                (addr != 0xa001 or mapper == 18 or mapper in (70, 89, 152, 180, 241))
                                for addr, value, mode in writes))
            os.unlink(log)
            selection["parameters"]["battery"] = True
            job["output"] += ".blocked"
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "error", (mapper, events))
            self.assertFalse(os.path.exists(log))

    def test_mmc2_mmc4_both_latches_and_ordered_chr_blocks(self):
        shutil.copyfile(PRODUCTION_MODULE, os.path.join(self.available, "nes.so"))
        for mapper, p, c in ((9, 128, 128), (10, 128, 128), (10, 256, 128)):
            for initial_fd in (False, True):
                name = "mmc-latch-%d-%d-%d" % (mapper, p, initial_fd)
                selection = self.v3_override(p, c)
                selection["parameters"]["mapper"] = mapper
                output = os.path.join(self.temp.name, name + ".nes")
                log = os.path.join(self.temp.name, name + ".writes")
                readlog = os.path.join(self.temp.name, name + ".reads")
                env = {"RETRODE_MOCK_NES_PRG_KIB": str(p),
                       "RETRODE_MOCK_NES_CHR_KIB": str(c),
                       "RETRODE_MOCK_NES_WRITELOG": log,
                       "RETRODE_MOCK_NES_READLOG": readlog}
                if initial_fd:
                    env["RETRODE_MOCK_NES_MMC2_INITIAL_FD"] = "1"
                job = {"command": "read_rom", "core": "nes", "request_id": name,
                       "output": output, "selection": selection}
                events = self.run_cli(mapper, [job], env)
                self.assertEqual(events[-1]["event"], "result", (name, events))
                with io.open(output, "rb") as handle:
                    self.assertEqual(handle.read()[16:], fixture_rom(mapper, p, c)[16:])
                with io.open(log, encoding="utf-8") as handle:
                    writes = [tuple(int(v) for v in line.split()) for line in handle]
                self.assertEqual(writes, [(0xa000, i, 10)
                    for i in range(p // (8 if mapper == 9 else 16))] +
                    [(addr, i, 10) for i in range(c // 4)
                     for addr in (0xb000, 0xc000)])
                with io.open(readlog, encoding="utf-8") as handle:
                    reads = [tuple(int(v) for v in line.split()) for line in handle]
                self.assertEqual([r for r in reads if r[2] == 11],
                    [(a, 512, 11) for i in range(c // 4)
                     for a in range(0, 0x1000, 512)])
                self.assertFalse(any(mode in (12, 17, 18, 19)
                                     for addr, size, mode in reads))

    def test_expansion_and_submapper_profiles(self):
        shutil.copyfile(PRODUCTION_MODULE, os.path.join(self.available, "nes.so"))
        for mapper, sub, p, c in ((21, 1, 256, 128), (25, 1, 128, 128),
                                  (25, 2, 256, 256), (28, 0, 1024, 0),
                                  (30, 0, 512, 0), (30, 1, 512, 0),
                                  (30, 2, 256, 0), (78, 1, 128, 128),
                                  (78, 3, 128, 128), (85, 1, 256, 256),
                                  (94, 0, 128, 0), (210, 1, 256, 256),
                                  (210, 2, 128, 128)):
            name = "expanded-%d-%d" % (mapper, sub)
            selection = self.v3_override(p, c)
            selection["parameters"].update(mapper=mapper, submapper=sub)
            output = os.path.join(self.temp.name, name + ".nes")
            log = os.path.join(self.temp.name, name + ".writes")
            env = {"RETRODE_MOCK_NES_PRG_KIB": str(p),
                   "RETRODE_MOCK_NES_CHR_KIB": str(c),
                   "RETRODE_MOCK_NES_SUBMAPPER": str(sub),
                   "RETRODE_MOCK_NES_WRITELOG": log}
            events = self.run_cli(mapper, [{"command": "probe", "core": "nes",
                                           "request_id": name + "-probe"}], env)
            self.assertEqual(events[-1]["event"], "probe_result", events)
            self.assertFalse(os.path.exists(log))
            job = {"command": "read_rom", "core": "nes", "request_id": name,
                   "output": output, "selection": selection}
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "result", (mapper, sub, events))
            with io.open(output, "rb") as handle:
                actual = handle.read()
            self.assertEqual(actual[16:], fixture_rom(mapper, p, c)[16:], (mapper, sub))
            if sub:
                self.assertEqual(actual[7] & 12, 8)
                self.assertEqual(actual[8], sub << 4)
                if mapper == 30:
                    self.assertEqual(actual[11], 9)
            with io.open(log, "r", encoding="utf-8") as handle:
                writes = [tuple(int(v) for v in line.split())
                          for line in handle if line.strip()]
            self.assertTrue(writes)
            if mapper == 28:
                self.assertTrue(all(addr in (0x5000, 0x8000) and mode == 10
                                    for addr, value, mode in writes))
            elif mapper in (30, 94):
                self.assertTrue(all(addr >= 0xc000 and mode == 10
                                    for addr, value, mode in writes))
            elif mapper == 25:
                expected = [(0x9001 if sub == 1 else 0x9004, 0, 10)]
                expected += [(0x8000, i, 10) for i in range(p // 8)]
                expected += [(addr, value, 10) for i in range(c)
                             for addr, value in ((0xb000, i & 15),
                                 (0xb002 if sub == 1 else 0xb008, i >> 4))]
                self.assertEqual(writes, expected)
            elif mapper == 21:
                self.assertEqual(writes, [(0xa000, i, 10) for i in range(p // 8)] +
                    [(addr, value, 10) for i in range(c)
                     for addr, value in ((0xb000, i & 15), (0xb002, i >> 4))])
            elif mapper == 85:
                ports = (0xa000, 0xa008, 0xb000, 0xb008,
                         0xc000, 0xc008, 0xd000, 0xd008)
                self.assertEqual(writes, [(0x8000, i, 10) for i in range(p // 8)] +
                    [(ports[i % 8], i, 10) for i in range(c)])
            elif mapper == 210:
                self.assertEqual(writes, [(0xe000 if i % 2 == 0 else 0xe800, i, 10)
                    for i in range(p // 8)] + [(0x8000, i, 10) for i in range(c)])
            else:
                self.assertTrue(all(addr >= 0x8000 and mode == 10
                                    for addr, value, mode in writes))
            os.unlink(log)
            selection["parameters"]["battery"] = True
            job["output"] += ".blocked"
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "error", events)
            self.assertFalse(os.path.exists(log))
            selection["parameters"]["battery"] = False
            selection["parameters"]["submapper"] = 15
            job["output"] += ".sub"
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "error", events)
            self.assertFalse(os.path.exists(log))

    def test_mmc5_bandai_namco_and_jy_profiles(self):
        shutil.copyfile(PRODUCTION_MODULE, os.path.join(self.available, "nes.so"))
        for mapper, sub, p, c in ((5, 0, 128, 128), (5, 0, 512, 512),
                                  (16, 4, 256, 256), (16, 5, 128, 128),
                                  (19, 2, 128, 128), (19, 3, 256, 256),
                                  (19, 5, 128, 128), (532, 0, 256, 256), (27, 0, 32, 8),
                                  (90, 0, 512, 512), (148, 0, 32, 64),
                                  (157, 0, 256, 0), (209, 0, 128, 512),
                                  (211, 0, 256, 256)):
            name = "asic-%d-%d-%d" % (mapper, sub, p)
            selection = self.v3_override(p, c)
            selection["parameters"].update(mapper=mapper, submapper=sub)
            output = os.path.join(self.temp.name, name + ".nes")
            log = os.path.join(self.temp.name, name + ".writes")
            env = {"RETRODE_MOCK_NES_PRG_KIB": str(p),
                   "RETRODE_MOCK_NES_CHR_KIB": str(c),
                   "RETRODE_MOCK_NES_SUBMAPPER": str(sub),
                   "RETRODE_MOCK_NES_WRITELOG": log}
            events = self.run_cli(mapper, [{"command": "probe", "core": "nes",
                                           "request_id": name + "-probe"}], env)
            self.assertEqual(events[-1]["event"], "probe_result", events)
            self.assertFalse(os.path.exists(log))
            job = {"command": "read_rom", "core": "nes", "request_id": name,
                   "output": output, "selection": selection}
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "result", (mapper, sub, events))
            with io.open(output, "rb") as handle:
                actual = handle.read()
            self.assertEqual(actual[16:], fixture_rom(mapper, p, c)[16:], (mapper, sub))
            if sub:
                self.assertEqual(actual[7] & 12, 8)
                self.assertEqual(actual[8], sub << 4)
            with io.open(log, "r", encoding="utf-8") as handle:
                writes = [tuple(int(v) for v in line.split())
                          for line in handle if line.strip()]
            self.assertTrue(writes)
            if mapper == 5:
                self.assertTrue(all(addr in (0x5100, 0x5101, 0x5114,
                                             0x5115, 0x5127, 0x5130)
                                    and mode == 10 for addr, value, mode in writes))
                self.assertTrue(all(value & 0x80 for addr, value, mode in writes
                                    if addr in (0x5114, 0x5115)))
            elif mapper == 16:
                base = 0x6000 if sub == 4 else 0x8000
                self.assertTrue(all(addr in (base, base + 8) and mode == 10
                                    for addr, value, mode in writes))
            elif mapper in (19, 532):
                if mapper == 532:
                    self.assertEqual(actual[7] & 12, 8)
                    self.assertEqual(actual[8], 2)
                expected = [(0xe000, 0, 10)] * 64
                expected += [(0xe000, i, 10) for i in range(p // 8)]
                expected += [(0xe800, 0xc0, 10)] * 65
                expected += [(0x8000 + (i % 8) * 0x800, i, 10)
                             for i in range(c)]
                self.assertEqual(writes, expected)
            else:
                self.assertTrue(all(addr >= 0x8000 and mode == 10
                                    for addr, value, mode in writes))
            os.unlink(log)
            selection["parameters"]["battery"] = True
            job["output"] += ".blocked"
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "error", (mapper, sub, events))
            self.assertFalse(os.path.exists(log))

    def test_outer_mmc3_families(self):
        shutil.copyfile(PRODUCTION_MODULE, os.path.join(self.available, "nes.so"))
        for mapper, sub, p, c in ((12, 0, 256, 512), (37, 0, 256, 256),
                                  (44, 0, 1024, 1024), (47, 0, 256, 256),
                                  (49, 0, 512, 512), (115, 0, 512, 512),
                                  (116, 0, 128, 512), (116, 2, 128, 128),
                                  (134, 0, 512, 512), (248, 0, 512, 512),
                                  (351, 0, 512, 512)):
            name = "outer-%d-%d" % (mapper, sub)
            selection = self.v3_override(p, c)
            selection["parameters"].update(mapper=mapper, submapper=sub)
            output = os.path.join(self.temp.name, name + ".nes")
            log = os.path.join(self.temp.name, name + ".writes")
            env = {"RETRODE_MOCK_NES_PRG_KIB": str(p),
                   "RETRODE_MOCK_NES_CHR_KIB": str(c),
                   "RETRODE_MOCK_NES_WRITELOG": log}
            events = self.run_cli(mapper, [{"command": "probe", "core": "nes",
                                           "request_id": name + "-probe"}], env)
            self.assertEqual(events[-1]["event"], "probe_result", events)
            self.assertFalse(os.path.exists(log))
            job = {"command": "read_rom", "core": "nes", "request_id": name,
                   "output": output, "selection": selection}
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "result", (mapper, sub, events))
            with io.open(output, "rb") as handle:
                actual = handle.read()
            self.assertEqual(actual[16:], fixture_rom(mapper, p, c)[16:], (mapper, sub))
            with io.open(log, "r", encoding="utf-8") as handle:
                writes = [tuple(int(v) for v in line.split())
                          for line in handle if line.strip()]
            self.assertTrue(all(0 <= value <= 255 and mode == 10
                                for addr, value, mode in writes))
            # Only the reviewed outer latch boards may enable the
            # MMC3 RAM-write output. Other profiles suppress the
            # upstream A001=80 write rather than enabling WRAM.
            ram_gate = [value for addr, value, mode in writes if addr == 0xa001]
            if mapper in (37, 47, 49):
                self.assertEqual(writes[0], (0xa001, 0x80, 10))
                self.assertEqual(ram_gate, [0x80, 0x80])
            elif mapper == 44:
                self.assertTrue(ram_gate)
                self.assertTrue(all(0x80 <= value <= 0x87 for value in ram_gate))
            else:
                self.assertEqual(ram_gate, [], mapper)
            outer_ports = {
                12: {0x4132}, 37: {0x6000}, 44: set(),
                47: {0x6000}, 49: {0x6000, 0x6800},
                115: {0x6000, 0x6001}, 116: {0x4100},
                134: {0x6000, 0x6001}, 248: {0x6000, 0x6001},
                351: {0x5000, 0x5001, 0x5002},
            }
            self.assertEqual(set(addr for addr, value, mode in writes
                                 if addr < 0x8000), outer_ports[mapper])
            self.assertTrue(all(addr in (0x8000, 0x8001, 0xa001)
                                for addr, value, mode in writes if addr >= 0x8000))
            if mapper == 47:
                self.assertEqual(set((addr, value) for addr, value, mode in writes
                                     if addr < 0x8000), {(0x6000, 0), (0x6000, 1)})
            os.unlink(log)
            selection["parameters"]["battery"] = True
            job["output"] += ".blocked"
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "error", (mapper, events))
            self.assertFalse(os.path.exists(log))

    def test_address_and_low_latch_profiles(self):
        shutil.copyfile(PRODUCTION_MODULE, os.path.join(self.available, "nes.so"))
        for mapper, p, c in ((31, 32, 0), (31, 1024, 0), (38, 128, 32),
                             (58, 128, 64), (61, 512, 0), (86, 128, 64),
                             (140, 128, 32), (140, 128, 128),
                             (200, 128, 64), (202, 128, 64), (212, 32, 16),
                             (212, 128, 64)):
            name = "latch-%d-%d-%d" % (mapper, p, c)
            selection = self.v3_override(p, c)
            selection["parameters"]["mapper"] = mapper
            output = os.path.join(self.temp.name, name + ".nes")
            log = os.path.join(self.temp.name, name + ".writes")
            env = {"RETRODE_MOCK_NES_PRG_KIB": str(p),
                   "RETRODE_MOCK_NES_CHR_KIB": str(c),
                   "RETRODE_MOCK_NES_WRITELOG": log}
            events = self.run_cli(mapper, [{"command": "probe", "core": "nes",
                                           "request_id": name + "-probe"}], env)
            self.assertEqual(events[-1]["event"], "probe_result", events)
            self.assertFalse(os.path.exists(log))
            job = {"command": "read_rom", "core": "nes", "request_id": name,
                   "output": output, "selection": selection}
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "result", (mapper, events))
            with io.open(output, "rb") as handle:
                actual = handle.read()
            self.assertEqual(actual, fixture_rom(mapper, p, c), mapper)
            with io.open(log, "r", encoding="utf-8") as handle:
                writes = [tuple(int(v) for v in line.split())
                          for line in handle if line.strip()]
            self.assertTrue(writes)
            self.assertTrue(all(mode == 10 for addr, value, mode in writes))
            if mapper == 31:
                self.assertEqual(writes, [(0x5ff8 + (i & 7), i, 10)
                                          for i in range(p // 4)])
            elif mapper in (38, 86, 140):
                self.assertTrue(all(addr == (0x7000 if mapper == 38 else 0x6000)
                                    for addr, value, mode in writes))
            else:
                # The mock independently refuses any data bus conflict.
                # Also verify exact address order, including CHR phase.
                if mapper == 58:
                    expected = [0x8000 + i for i in range(0, p // 16, 2)]
                    expected += [0x8000 + (i << 3) for i in range(c // 8)]
                elif mapper == 61:
                    expected = [0x8010 | ((i & 1) << 5) | (i >> 1)
                                for i in range(p // 16)]
                elif mapper == 202:
                    expected = [0x8000 | (i << 1)
                                for i in range(p // 16)]
                    expected += [0x8000 | (i << 1) for i in range(c // 8)]
                else:
                    expected = [0x8000 + i for i in range(p // 16)]
                    expected += [0x8000 + i for i in range(c // 8)]
                self.assertEqual([addr for addr, value, mode in writes], expected)
            os.unlink(log)
            selection["parameters"]["battery"] = True
            job["output"] += ".blocked"
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "error", (mapper, events))
            self.assertFalse(os.path.exists(log))

    def test_non_power_of_two_and_combined_latch(self):
        shutil.copyfile(PRODUCTION_MODULE, os.path.join(self.available, "nes.so"))
        for mapper, p, c in ((63, 3072, 0), (107, 128, 64),
                             (203, 64, 32), (228, 256, 128),
                             (228, 1536, 512), (229, 512, 256)):
            name = "combined-%d-%d" % (mapper, p)
            selection = self.v3_override(p, c)
            selection["parameters"]["mapper"] = mapper
            output = os.path.join(self.temp.name, name + ".nes")
            log = os.path.join(self.temp.name, name + ".writes")
            env = {"RETRODE_MOCK_NES_PRG_KIB": str(p),
                   "RETRODE_MOCK_NES_CHR_KIB": str(c),
                   "RETRODE_MOCK_NES_WRITELOG": log}
            events = self.run_cli(mapper, [{"command": "probe", "core": "nes",
                                           "request_id": name + "-probe"}], env)
            self.assertEqual(events[-1]["event"], "probe_result", events)
            self.assertFalse(os.path.exists(log))
            job = {"command": "read_rom", "core": "nes", "request_id": name,
                   "output": output, "selection": selection}
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "result", (mapper, p, events))
            with io.open(output, "rb") as handle:
                actual = handle.read()
            self.assertEqual(actual, fixture_rom(mapper, p, c), (mapper, p))
            with io.open(log, "r", encoding="utf-8") as handle:
                writes = [tuple(int(v) for v in line.split())
                          for line in handle if line.strip()]
            self.assertTrue(all(addr >= 0x8000 and mode == 10
                                for addr, value, mode in writes))
            if mapper == 63:
                self.assertEqual([addr for addr, value, mode in writes],
                                 [0x8000 + i * 4 for i in range(192)])
            if mapper == 228:
                expected = [(0x8000, 0, 10)]
                expected += [(0x8000 + i * 128, 0, 10)
                             for i in range(min(p, 1024) // 32)]
                if p == 1536:
                    expected += [(0x9800 + i * 128, 0, 10) for i in range(16)]
                expected += [(0x8000, 0, 10)]
                expected += [(0x8000 + (i >> 2), i & 3, 10)
                             for i in range(c // 8)]
                self.assertEqual(writes, expected)
                self.assertNotIn(2, [(addr >> 11) & 3 for addr, value, mode in writes])
            os.unlink(log)
            selection["parameters"]["battery"] = True
            job["output"] += ".blocked"
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "error", events)
            self.assertFalse(os.path.exists(log))
            if mapper == 228:
                selection["parameters"]["battery"] = False
                selection["parameters"]["chr_kib"] = 128 if c == 512 else 512
                job["output"] += ".wronggeometry"
                events = self.run_cli(mapper, [job], env)
                self.assertEqual(events[-1]["event"], "error", events)
                self.assertFalse(os.path.exists(log))

    def test_explicit_m2_pulse_modes(self):
        shutil.copyfile(PRODUCTION_MODULE, os.path.join(self.available, "nes.so"))
        for mapper, p, c in ((57, 128, 128), (59, 128, 64),
                             (226, 512, 0), (226, 2048, 0),
                             (237, 1024, 0), (289, 512, 0),
                             (314, 1024, 0), (332, 128, 64),
                             (332, 256, 128)):
            name = "pulse-%d-%d" % (mapper, p)
            selection = self.v3_override(p, c)
            selection["parameters"]["mapper"] = mapper
            output = os.path.join(self.temp.name, name + ".nes")
            log = os.path.join(self.temp.name, name + ".writes")
            readlog = os.path.join(self.temp.name, name + ".reads")
            env = {"RETRODE_MOCK_NES_PRG_KIB": str(p),
                   "RETRODE_MOCK_NES_CHR_KIB": str(c),
                   "RETRODE_MOCK_NES_WRITELOG": log,
                   "RETRODE_MOCK_NES_READLOG": readlog}
            events = self.run_cli(mapper, [{"command": "probe", "core": "nes",
                                           "request_id": name + "-probe"}], env)
            self.assertEqual(events[-1]["event"], "probe_result", events)
            self.assertFalse(os.path.exists(log))
            os.unlink(readlog)
            job = {"command": "read_rom", "core": "nes", "request_id": name,
                   "output": output, "selection": selection}
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "result", (mapper, p, events))
            with io.open(output, "rb") as handle:
                actual = handle.read()
            self.assertEqual(actual[16:], fixture_rom(mapper, p, c)[16:], (mapper, p))
            with io.open(log, "r", encoding="utf-8") as handle:
                writes = [tuple(int(v) for v in line.split())
                          for line in handle if line.strip()]
            with io.open(readlog, "r", encoding="utf-8") as handle:
                reads = [tuple(int(v) for v in line.split())
                         for line in handle if line.strip()]
            self.assertTrue(writes)
            self.assertTrue(all(mode == (19 if mapper == 59 else 17)
                                for addr, value, mode in writes))
            if mapper in (57, 226, 289, 332):
                self.assertEqual(sum(size for addr, size, mode in reads if mode == 17),
                                 p * 1024)
            if mapper in (57, 332):
                self.assertEqual(sum(size for addr, size, mode in reads if mode == 18),
                                 c * 1024)
            os.unlink(log)
            selection["parameters"]["battery"] = True
            job["output"] += ".blocked"
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "error", events)
            self.assertFalse(os.path.exists(log))

    def test_special_nes_modes_fail_without_fallback(self):
        shutil.copyfile(PRODUCTION_MODULE, os.path.join(self.available, "nes.so"))
        for mapper, p, c, mode in ((45, 512, 512, 12),
                                  (57, 128, 128, 17),
                                  (57, 128, 128, 18),
                                  (59, 128, 64, 19)):
            name = "special-fail-%d-%d" % (mapper, mode)
            selection = self.v3_override(p, c)
            selection["parameters"]["mapper"] = mapper
            output = os.path.join(self.temp.name, name + ".nes")
            reads = output + ".reads"
            attempts = output + ".attempts"
            env = {"RETRODE_MOCK_NES_PRG_KIB": str(p),
                   "RETRODE_MOCK_NES_CHR_KIB": str(c),
                   "RETRODE_MOCK_NES_READLOG": reads,
                   "RETRODE_MOCK_NES_WRITE_ATTEMPTS": attempts}
            if mode == 19:
                env["RETRODE_MOCK_NES_WRITE_FAIL"] = "1"
            else:
                env["RETRODE_MOCK_NES_FAIL_READ_MODE"] = str(mode)
            job = {"command": "read_rom", "core": "nes", "request_id": name,
                   "output": output, "selection": selection}
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "error", (name, events))
            self.assertFalse(os.path.exists(output))
            if mode == 19:
                with io.open(attempts, encoding="utf-8") as handle:
                    writes = [tuple(int(v) for v in line.split()) for line in handle]
                self.assertEqual(len(writes), 1)
                self.assertEqual(writes[0][2], 19)
            else:
                with io.open(reads, encoding="utf-8") as handle:
                    trace = [tuple(int(v) for v in line.split()) for line in handle]
                self.assertEqual(trace[-1][2], mode)
                self.assertEqual(sum(r[2] == mode for r in trace), 1)

    def test_cyclic_mmc3_and_fixed_prg_chr_latches(self):
        shutil.copyfile(PRODUCTION_MODULE, os.path.join(self.available, "nes.so"))
        for mapper, p, c in ((45, 256, 0), (45, 512, 512), (45, 1024, 1024),
                             (87, 16, 16), (87, 32, 32), (155, 128, 128),
                             (184, 32, 16), (184, 32, 32)):
            name = "cyclic-%d-%d-%d" % (mapper, p, c)
            selection = self.v3_override(p, c)
            selection["parameters"]["mapper"] = mapper
            output = os.path.join(self.temp.name, name + ".nes")
            log = os.path.join(self.temp.name, name + ".writes")
            readlog = os.path.join(self.temp.name, name + ".reads")
            env = {"RETRODE_MOCK_NES_PRG_KIB": str(p),
                   "RETRODE_MOCK_NES_CHR_KIB": str(c),
                   "RETRODE_MOCK_NES_WRITELOG": log,
                   "RETRODE_MOCK_NES_READLOG": readlog}
            job = {"command": "read_rom", "core": "nes", "request_id": name,
                   "output": output, "selection": selection}
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "result", (mapper, p, events))
            with io.open(output, "rb") as handle:
                actual = handle.read()
            self.assertEqual(actual[16:], fixture_rom(mapper, p, c)[16:], (mapper, p))
            with io.open(log, "r", encoding="utf-8") as handle:
                writes = [tuple(int(v) for v in line.split()) for line in handle]
            with io.open(readlog, "r", encoding="utf-8") as handle:
                reads = [tuple(int(v) for v in line.split()) for line in handle]
            if mapper == 45:
                self.assertEqual(writes.count((0x6001, 0, 10)), 2 if c else 1)
                self.assertEqual(sum(addr == 0x6000 for addr, value, mode in writes),
                                 4 * (p + c) * 2)
                self.assertEqual(sum(size for addr, size, mode in reads if mode == 12),
                                 c * 1024)
            elif mapper in (87, 184):
                self.assertTrue(all(addr == 0x6000 and mode == 10
                                    for addr, value, mode in writes))
            else:
                self.assertTrue(all(addr in (0x8000, 0xa000, 0xe000) and mode == 10
                                    for addr, value, mode in writes))
            os.unlink(log)
            selection["parameters"]["battery"] = True
            job["output"] += ".blocked"
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "error", (mapper, events))
            self.assertFalse(os.path.exists(log))

    def test_simple_nina_gtrom_and_address_latches(self):
        shutil.copyfile(PRODUCTION_MODULE, os.path.join(self.available, "nes.so"))
        for mapper, p, c in ((79, 32, 16), (79, 64, 64), (113, 256, 128),
                             (146, 64, 64), (111, 512, 0), (174, 128, 64),
                             (177, 512, 0), (177, 1024, 0), (240, 128, 128)):
            name = "simple-%d-%d-%d" % (mapper, p, c)
            selection = self.v3_override(p, c)
            selection["parameters"]["mapper"] = mapper
            output = os.path.join(self.temp.name, name + ".nes")
            log = os.path.join(self.temp.name, name + ".writes")
            readlog = os.path.join(self.temp.name, name + ".reads")
            env = {"RETRODE_MOCK_NES_PRG_KIB": str(p),
                   "RETRODE_MOCK_NES_CHR_KIB": str(c),
                   "RETRODE_MOCK_NES_WRITELOG": log,
                   "RETRODE_MOCK_NES_READLOG": readlog}
            events = self.run_cli(mapper, [{"command": "probe", "core": "nes",
                                           "request_id": name + "-probe"}], env)
            self.assertEqual(events[-1]["event"], "probe_result", events)
            self.assertFalse(os.path.exists(log))
            job = {"command": "read_rom", "core": "nes", "request_id": name,
                   "output": output, "selection": selection}
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "result", (mapper, p, events))
            with io.open(output, "rb") as handle:
                actual = handle.read()
            self.assertEqual(actual[16:], fixture_rom(mapper, p, c)[16:], (mapper, p))
            with io.open(log, "r", encoding="utf-8") as handle:
                writes = [tuple(int(v) for v in line.split()) for line in handle]
            if mapper in (79, 113, 146):
                expected = [(0x4100, i << 3, 10) for i in range(p // 32)]
                expected += [(0x4100, (i & 7) | ((i & 8) << 3), 10)
                             for i in range(c // 8)]
                self.assertEqual(writes, expected)
            elif mapper == 111:
                self.assertEqual(writes, [(0x5000, i, 10) for i in range(16)])
                self.assertEqual(actual[7] & 12, 8)
                self.assertEqual(actual[11], 9)
                self.assertTrue(actual[6] & 8)
                with io.open(readlog, "r", encoding="utf-8") as handle:
                    self.assertTrue(all(int(line.split()[0]) >= 0x8000
                                        for line in handle if int(line.split()[2]) == 10))
            elif mapper == 174:
                expected = [0xff00 + (i << 4) for i in range(8)]
                expected += [0xff00 + (i << 1) for i in range(8)]
                self.assertEqual([addr for addr, value, mode in writes], expected)
            elif mapper == 177:
                self.assertEqual(writes, [(0x8000, i, 10) for i in range(p // 32)])
            elif mapper == 240:
                self.assertEqual(writes, [(0x5fff, i << 4, 10) for i in range(4)] +
                                 [(0x5fff, i, 10) for i in range(16)])
            os.unlink(log)
            selection["parameters"]["battery"] = True
            job["output"] += ".blocked"
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "error", (mapper, events))
            self.assertFalse(os.path.exists(log))

    def test_discrete_mixed_chr_and_multicart_latches(self):
        shutil.copyfile(PRODUCTION_MODULE, os.path.join(self.available, "nes.so"))
        for mapper, sub, p, c in ((15, 0, 1024, 0), (77, 0, 128, 32),
                                  (225, 0, 256, 128), (225, 0, 2048, 1024),
                                  (242, 1, 640, 0), (255, 0, 2048, 1024)):
            name = "discrete-%d-%d" % (mapper, p)
            selection = self.v3_override(p, c)
            selection["parameters"].update(mapper=mapper, submapper=sub)
            output = os.path.join(self.temp.name, name + ".nes")
            log = os.path.join(self.temp.name, name + ".writes")
            env = {"RETRODE_MOCK_NES_PRG_KIB": str(p),
                   "RETRODE_MOCK_NES_CHR_KIB": str(c),
                   "RETRODE_MOCK_NES_WRITELOG": log}
            events = self.run_cli(mapper, [{"command": "probe", "core": "nes",
                                           "request_id": name + "-probe"}], env)
            self.assertEqual(events[-1]["event"], "probe_result", events)
            self.assertFalse(os.path.exists(log))
            job = {"command": "read_rom", "core": "nes", "request_id": name,
                   "output": output, "selection": selection}
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "result", (mapper, p, events))
            with io.open(output, "rb") as handle:
                actual = handle.read()
            self.assertEqual(actual[16:], fixture_rom(mapper, p, c)[16:], (mapper, p))
            with io.open(log, "r", encoding="utf-8") as handle:
                writes = [tuple(int(v) for v in line.split()) for line in handle]
            self.assertTrue(all(addr >= 0x8000 and mode == 10 for addr, value, mode in writes))
            if mapper == 15:
                self.assertTrue(all(not (addr & 3) for addr, value, mode in writes))
                self.assertEqual([value for addr, value, mode in writes], list(range(0, 64, 2)))
            elif mapper == 77:
                self.assertEqual([value for addr, value, mode in writes],
                                 list(range(4)) + [i << 4 for i in range(16)])
                self.assertEqual(actual[7] & 12, 8)
                self.assertEqual(actual[11], 7)
                self.assertTrue(actual[6] & 8)
            elif mapper in (225, 255):
                expected = [0x9000 + ((i & 0x40) << 8) + ((i & 63) << 6)
                            for i in range(p // 16)]
                expected += [0x8000 + ((i & 0x40) << 8) + (i & 63)
                             for i in range(c // 8)]
                self.assertEqual([addr for addr, value, mode in writes], expected)
            elif mapper == 242:
                self.assertEqual([addr for addr, value, mode in writes],
                                 [0x8400 + 4*i for i in range(32)] +
                                 [0x8000 + 4*i for i in range(8)])
                self.assertEqual(actual[8], 0x10)
            os.unlink(log)
            selection["parameters"]["battery"] = True
            job["output"] += ".blocked"
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "error", (mapper, events))
            self.assertFalse(os.path.exists(log))

    def test_kaiser_and_simple_address_latches(self):
        shutil.copyfile(PRODUCTION_MODULE, os.path.join(self.available, "nes.so"))
        for mapper, p, c in ((56, 256, 128), (201, 32, 8), (201, 128, 64),
                             (214, 16, 8), (214, 64, 32), (235, 1024, 0)):
            name = "simple-address-%d-%d" % (mapper, p)
            selection = self.v3_override(p, c)
            selection["parameters"]["mapper"] = mapper
            output = os.path.join(self.temp.name, name + ".nes")
            log = os.path.join(self.temp.name, name + ".writes")
            env = {"RETRODE_MOCK_NES_PRG_KIB": str(p),
                   "RETRODE_MOCK_NES_CHR_KIB": str(c),
                   "RETRODE_MOCK_NES_WRITELOG": log}
            events = self.run_cli(mapper, [{"command": "probe", "core": "nes",
                                           "request_id": name + "-probe"}], env)
            self.assertEqual(events[-1]["event"], "probe_result", events)
            self.assertFalse(os.path.exists(log))
            job = {"command": "read_rom", "core": "nes", "request_id": name,
                   "output": output, "selection": selection}
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "result", (mapper, p, events))
            with io.open(output, "rb") as handle:
                actual = handle.read()
            self.assertEqual(actual[16:], fixture_rom(mapper, p, c)[16:], (mapper, p))
            with io.open(log, "r", encoding="utf-8") as handle:
                writes = [tuple(int(v) for v in line.split()) for line in handle]
            if mapper == 56:
                expected = []
                for i in range(32):
                    expected.extend([(0xe000, 1, 10), (0xf000, i, 10)])
                expected.extend((0xfc00, i, 10) for i in range(128))
                self.assertEqual(writes, expected)
                self.assertEqual(actual[7] & 12, 8)
                self.assertEqual(actual[10], 7)
            else:
                stride = 4 if mapper == 214 else 1
                bank_kib = 16 if mapper == 214 else 32
                expected = [0x8000 + i * stride for i in range(p // bank_kib)]
                expected += [0x8000 + i for i in range(c // 8)]
                self.assertEqual([addr for addr, value, mode in writes], expected)
                self.assertTrue(all(mode == 10 for addr, value, mode in writes))
            os.unlink(log)
            selection["parameters"]["battery"] = True
            job["output"] += ".blocked"
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "error", (mapper, events))
            self.assertFalse(os.path.exists(log))
            if mapper == 235:
                selection["parameters"].update(battery=False, prg_kib=2048)
                job["output"] += ".unsupported-chip"
                events = self.run_cli(mapper, [job], env)
                self.assertEqual(events[-1]["event"], "error", events)
                self.assertFalse(os.path.exists(log))

    def test_vrc_and_taito_register_profiles(self):
        shutil.copyfile(PRODUCTION_MODULE, os.path.join(self.available, "nes.so"))
        for mapper, sub, p, c in ((23, 1, 128, 128), (23, 2, 128, 128),
                                  (23, 3, 128, 128), (73, 0, 128, 0),
                                  (80, 0, 128, 128), (82, 0, 128, 128),
                                  (82, 0, 128, 256), (207, 0, 256, 128)):
            name = "vrc-taito-%d-%d-%d" % (mapper, sub, c)
            selection = self.v3_override(p, c)
            selection["parameters"].update(mapper=mapper, submapper=sub)
            output = os.path.join(self.temp.name, name + ".nes")
            log = os.path.join(self.temp.name, name + ".writes")
            env = {"RETRODE_MOCK_NES_PRG_KIB": str(p),
                   "RETRODE_MOCK_NES_CHR_KIB": str(c),
                   "RETRODE_MOCK_NES_SUBMAPPER": str(sub),
                   "RETRODE_MOCK_NES_WRITELOG": log}
            events = self.run_cli(mapper, [{"command": "probe", "core": "nes",
                                           "request_id": name + "-probe"}], env)
            self.assertEqual(events[-1]["event"], "probe_result", events)
            self.assertFalse(os.path.exists(log))
            job = {"command": "read_rom", "core": "nes", "request_id": name,
                   "output": output, "selection": selection}
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "result", (mapper, sub, events))
            with io.open(output, "rb") as handle:
                actual = handle.read()
            self.assertEqual(actual[16:], fixture_rom(mapper, p, c)[16:], (mapper, sub))
            with io.open(log, "r", encoding="utf-8") as handle:
                writes = [tuple(int(v) for v in line.split()) for line in handle]
            if mapper == 23:
                expected = [] if sub == 3 else [(0x9008 if sub == 2 else 0x9002, 0, 10)]
                expected += [(0x8000, i, 10) for i in range(p // 8)]
                expected += [(0x8000, 15, 10)]
                for i in range(c):
                    expected.extend([(0xb000, i & 15, 10),
                                     (0xb004 if sub == 2 else 0xb001, i >> 4, 10)])
                self.assertEqual(writes, expected)
                self.assertEqual(actual[8], sub << 4)
            elif mapper == 73:
                self.assertEqual(writes, [(0xf000, i, 10) for i in range(8)])
            else:
                expected = [(0x7efa, i << (2 if mapper == 82 else 0), 10)
                            for i in range(p // 8)]
                expected.append((0x7ef6, 0, 10))
                for i in range(0, c // 2, 2):
                    expected.extend([(0x7ef0, i << 1, 10),
                                     (0x7ef1, (i + 1) << 1, 10)])
                self.assertEqual(writes, expected)
                self.assertFalse(any(0x7ef7 <= addr <= 0x7ef9
                                     for addr, value, mode in writes))
            os.unlink(log)
            selection["parameters"]["battery"] = True
            job["output"] += ".blocked"
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "error", (mapper, events))
            self.assertFalse(os.path.exists(log))

    def test_sunsoft3_vrc1_short_register_strobe(self):
        shutil.copyfile(PRODUCTION_MODULE, os.path.join(self.available, "nes.so"))
        for mapper in (67, 75):
            name = "reg-strobe-%d" % mapper
            selection = self.v3_override(128, 128)
            selection["parameters"]["mapper"] = mapper
            output = os.path.join(self.temp.name, name + ".nes")
            log = os.path.join(self.temp.name, name + ".writes")
            env = {"RETRODE_MOCK_NES_PRG_KIB": "128",
                   "RETRODE_MOCK_NES_CHR_KIB": "128",
                   "RETRODE_MOCK_NES_WRITELOG": log}
            events = self.run_cli(mapper, [{"command": "probe", "core": "nes",
                                           "request_id": name + "-probe"}], env)
            self.assertEqual(events[-1]["event"], "probe_result", events)
            self.assertFalse(os.path.exists(log))
            job = {"command": "read_rom", "core": "nes", "request_id": name,
                   "output": output, "selection": selection}
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "result", (mapper, events))
            with io.open(output, "rb") as handle:
                actual = handle.read()
            self.assertEqual(actual[16:], fixture_rom(mapper, 128, 128)[16:])
            with io.open(log, "r", encoding="utf-8") as handle:
                writes = [tuple(int(v) for v in line.split()) for line in handle]
            if mapper == 67:
                expected = [(0xf800, i, 14) for i in range(8)]
                expected += [(0x8800, i, 10) for i in range(64)]
            else:
                expected = [(0x8000, i, 10) for i in range(16)]
                for i in range(32):
                    expected.extend([(0xe000, i & 15, 14), (0x9000, (i & 16) >> 3, 10)])
            self.assertEqual(writes, expected)
            os.unlink(log)
            selection["parameters"]["battery"] = True
            job["output"] += ".blocked"
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "error", events)
            self.assertFalse(os.path.exists(log))
            selection["parameters"]["battery"] = False
            job["output"] += ".oldkernel"
            no_strobe = dict(env, RETRODE_MOCK_NES_NO_REG_STROBE="1")
            events = self.run_cli(mapper, [job], no_strobe)
            self.assertEqual(events[-1]["event"], "error", events)
            if os.path.exists(log):
                with io.open(log, "r", encoding="utf-8") as handle:
                    writes = [tuple(int(v) for v in line.split()) for line in handle]
                self.assertEqual(writes, [(0x8000, i, 10) for i in range(16)]
                                 if mapper == 75 else [])

    def test_fds_conversion_cpu_rom_windows(self):
        shutil.copyfile(PRODUCTION_MODULE, os.path.join(self.available, "nes.so"))
        for mapper, p, c in ((42, 128, 0), (42, 128, 128),
                             (50, 128, 0), (120, 96, 0), (125, 128, 0)):
            name = "fds-window-%d-%d" % (mapper, c)
            selection = self.v3_override(p, c)
            selection["parameters"]["mapper"] = mapper
            output = os.path.join(self.temp.name, name + ".nes")
            log = os.path.join(self.temp.name, name + ".writes")
            readlog = os.path.join(self.temp.name, name + ".reads")
            env = {"RETRODE_MOCK_NES_PRG_KIB": str(p),
                   "RETRODE_MOCK_NES_CHR_KIB": str(c),
                   "RETRODE_MOCK_NES_WRITELOG": log,
                   "RETRODE_MOCK_NES_READLOG": readlog}
            events = self.run_cli(mapper, [{"command": "probe", "core": "nes",
                                           "request_id": name + "-probe"}], env)
            self.assertEqual(events[-1]["event"], "probe_result", events)
            self.assertFalse(os.path.exists(log))
            if os.path.exists(readlog):
                os.unlink(readlog)
            job = {"command": "read_rom", "core": "nes", "request_id": name,
                   "output": output, "selection": selection}
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "result", (mapper, c, events))
            with io.open(output, "rb") as handle:
                actual = handle.read()
            self.assertEqual(actual[16:], fixture_rom(mapper, p, c)[16:], (mapper, c))
            self.assertEqual(actual[4], p // 16)
            with io.open(log, "r", encoding="utf-8") as handle:
                writes = [tuple(int(v) for v in line.split()) for line in handle]
            with io.open(readlog, "r", encoding="utf-8") as handle:
                reads = [tuple(int(v) for v in line.split()) for line in handle]
            if mapper == 42:
                expected = [(0xe000, i, 10) for i in range(12)]
                expected += [(0x8000, i, 10) for i in range(c // 8)]
                low_bytes = 96 * 1024
            elif mapper == 50:
                expected = [(0x4022, (i & 8) | ((i & 3) << 1) | ((i & 4) >> 2), 10)
                            for i in range(16)]
                low_bytes = 0
            elif mapper == 120:
                expected = [(0x41ff, i, 10) for i in range(8)]
                low_bytes = 64 * 1024
            else:
                expected = [(0x6000, i, 10) for i in range(16)]
                low_bytes = 128 * 1024
                self.assertEqual(actual[7] & 12, 8)
                self.assertEqual(actual[10:12], b"\x07\x07")
            self.assertEqual(writes, expected)
            self.assertEqual(sum(size for addr, size, mode in reads
                                 if mode == 10 and addr < 0x8000), low_bytes)
            os.unlink(log)
            selection["parameters"]["battery"] = True
            job["output"] += ".blocked"
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "error", (mapper, events))
            self.assertFalse(os.path.exists(log))

    def test_txc_ntdec_and_gk_address_latches(self):
        shutil.copyfile(PRODUCTION_MODULE, os.path.join(self.available, "nes.so"))
        for mapper, p, c in ((189, 128, 128), (189, 256, 256),
                             (213, 128, 64), (221, 512, 0), (288, 128, 64)):
            name = "txc-ntdec-gk-%d-%d" % (mapper, p)
            selection = self.v3_override(p, c)
            selection["parameters"]["mapper"] = mapper
            output = os.path.join(self.temp.name, name + ".nes")
            log = os.path.join(self.temp.name, name + ".writes")
            env = {"RETRODE_MOCK_NES_PRG_KIB": str(p),
                   "RETRODE_MOCK_NES_CHR_KIB": str(c),
                   "RETRODE_MOCK_NES_WRITELOG": log}
            events = self.run_cli(mapper, [{"command": "probe", "core": "nes",
                                           "request_id": name + "-probe"}], env)
            self.assertEqual(events[-1]["event"], "probe_result", events)
            self.assertFalse(os.path.exists(log))
            job = {"command": "read_rom", "core": "nes", "request_id": name,
                   "output": output, "selection": selection}
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "result", (mapper, p, events))
            with io.open(output, "rb") as handle:
                actual = handle.read()
            self.assertEqual(actual[16:], fixture_rom(mapper, p, c)[16:], (mapper, p))
            with io.open(log, "r", encoding="utf-8") as handle:
                writes = [tuple(int(v) for v in line.split()) for line in handle]
            if mapper == 189:
                expected = [(0x4132, i << 4, 10) for i in range(p // 32)]
                for i in range(c):
                    expected.extend([(0x8000, 2, 10), (0x8001, i, 10)])
                self.assertEqual(writes, expected)
            else:
                if mapper == 213:
                    expected = [0x8000 + 2*i for i in range(p // 32)]
                    expected += [0x8000 + 8*i for i in range(c // 8)]
                elif mapper == 221:
                    expected = []
                    for i in range(p // 16):
                        expected.extend([0x8000 + ((i << 2) & 0xe0),
                                         0xc000 + (i & 7)])
                else:
                    expected = [0x8000 + 8*i for i in range(p // 32)]
                    expected += [0x8000 + i for i in range(c // 8)]
                self.assertEqual([addr for addr, value, mode in writes], expected)
                self.assertTrue(all(mode == 10 for addr, value, mode in writes))
            os.unlink(log)
            selection["parameters"]["battery"] = True
            job["output"] += ".blocked"
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "error", events)
            self.assertFalse(os.path.exists(log))

    def test_smd172_supervisor_read_only(self):
        shutil.copyfile(PRODUCTION_MODULE, os.path.join(self.available, "nes.so"))
        for sub, p in ((2, 512), (3, 1024)):
            name = "smd172-%d" % sub
            selection = self.v3_override(p, 0)
            selection["parameters"].update(mapper=446, submapper=sub)
            log = os.path.join(self.temp.name, name + ".writes")
            env = {"RETRODE_MOCK_NES_PRG_KIB": str(p),
                   "RETRODE_MOCK_NES_CHR_KIB": "0",
                   "RETRODE_MOCK_NES_SUBMAPPER": str(sub),
                   "RETRODE_MOCK_NES_WRITELOG": log}
            events = self.run_cli(446, [{"command": "probe", "core": "nes",
                                        "request_id": name + "-probe"}], env)
            self.assertEqual(events[-1]["event"], "probe_result", events)
            self.assertFalse(os.path.exists(log))
            job = {"command": "read_rom", "core": "nes", "request_id": name,
                   "output": os.path.join(self.temp.name, name + ".nes"),
                   "selection": selection}
            events = self.run_cli(446, [job], env)
            self.assertEqual(events[-1]["event"], "result", events)
            with io.open(job["output"], "rb") as handle:
                actual = handle.read()
            self.assertEqual(actual[16:], fixture_rom(446, p, 0)[16:])
            self.assertEqual(actual[11], 11 if sub == 2 else 12)
            with io.open(log, "r", encoding="utf-8") as handle:
                writes = [tuple(int(v) for v in line.split()) for line in handle]
            self.assertEqual(writes, [(0x5002, 0, 10)] +
                             [(0x5001, i, 10) for i in range(p // 8)])
            os.unlink(log)
            for params in ({"battery": True}, {"battery": False, "submapper": 0},
                           {"submapper": 3 if sub == 2 else 2}):
                selection["parameters"].update(params)
                job["output"] += ".blocked"
                events = self.run_cli(446, [job], env)
                self.assertEqual(events[-1]["event"], "error", events)
                self.assertFalse(os.path.exists(log))

    def test_fds43_and_mmc3_52(self):
        shutil.copyfile(PRODUCTION_MODULE, os.path.join(self.available, "nes.so"))
        for mapper, p, c in ((43, 80, 8), (52, 512, 512)):
            name = "fds43-mmc3-52-%d" % mapper
            selection = self.v3_override(p, c)
            selection["parameters"]["mapper"] = mapper
            log = os.path.join(self.temp.name, name + ".writes")
            env = {"RETRODE_MOCK_NES_PRG_KIB": str(p),
                   "RETRODE_MOCK_NES_CHR_KIB": str(c),
                   "RETRODE_MOCK_NES_WRITELOG": log}
            events = self.run_cli(mapper, [{"command": "probe", "core": "nes",
                                           "request_id": name + "-probe"}], env)
            self.assertEqual(events[-1]["event"], "probe_result", events)
            self.assertFalse(os.path.exists(log))
            job = {"command": "read_rom", "core": "nes", "request_id": name,
                   "output": os.path.join(self.temp.name, name + ".nes"),
                   "selection": selection}
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "result", events)
            with io.open(job["output"], "rb") as handle:
                actual = handle.read()
            self.assertEqual(actual[16:], fixture_rom(mapper, p, c)[16:], (mapper, p, c))
            with io.open(log, "r", encoding="utf-8") as handle:
                writes = [tuple(int(v) for v in line.split()) for line in handle]
            if mapper == 43:
                self.assertEqual(writes, [(0x4120, 0, 10)] +
                    [(0x4022, i, 10) for i in (1, 0, 2, 4, 6)] +
                    [(0x4120, 1, 10), (0x4120, 0, 10)])
                self.assertEqual(actual[4], 5)
            else:
                expected = [(0xa001, 0x80, 10)]
                for i in range(p // 8):
                    expected.extend([(0x6000, (i & 0x70) >> 4, 10),
                                     (0x8000, 6, 10), (0x8001, i, 10)])
                expected.append((0xa001, 0x80, 10))
                for i in range(c):
                    expected.extend([(0x6000, (i & 0x180) >> 3, 10),
                                     (0x8000, 2, 10), (0x8001, i & 255, 10)])
                self.assertEqual(writes, expected)
            os.unlink(log)
            selection["parameters"]["battery"] = True
            job["output"] += ".blocked"
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "error", events)
            self.assertFalse(os.path.exists(log))

    def test_fs303_chr_overlay_disable(self):
        shutil.copyfile(PRODUCTION_MODULE, os.path.join(self.available, "nes.so"))
        selection = self.v3_override(512, 256)
        selection["parameters"].update(mapper=195, battery=False)
        log = os.path.join(self.temp.name, "fs303.writes")
        output = os.path.join(self.temp.name, "fs303.nes")
        env = {"RETRODE_MOCK_NES_PRG_KIB": "512",
               "RETRODE_MOCK_NES_CHR_KIB": "256",
               "RETRODE_MOCK_NES_WRITELOG": log}
        events = self.run_cli(195, [{"command": "probe", "core": "nes",
                                    "request_id": "fs303-probe"}], env)
        self.assertEqual(events[-1]["event"], "probe_result", events)
        self.assertFalse(os.path.exists(log))
        job = {"command": "read_rom", "core": "nes", "request_id": "fs303-read",
               "output": output, "selection": selection}
        events = self.run_cli(195, [job], env)
        self.assertEqual(events[-1]["event"], "result", events)
        fixture = fixture_rom(195, 512, 256)
        with io.open(output, "rb") as handle:
            actual = handle.read()
        self.assertEqual(actual[16:], fixture[16:])
        self.assertEqual(actual[7] & 12, 8)
        self.assertEqual(actual[10:12], bytes(bytearray([0, 7])))
        with io.open(log, "r", encoding="utf-8") as handle:
            writes = [tuple(int(v) for v in line.split())
                      for line in handle if line.strip()]
        expected = [(0xa001, 0, 10)]
        for i in range(64):
            expected.extend([(0x8000, 6, 10), (0x8001, i, 10)])
        expected.extend([(0xa001, 0, 10), (0x8000, 2, 10), (0x8001, 0xca, 10),
                         (0x1000, fixture[16 + 512 * 1024 + 0xca * 1024], 11)])
        for i in range(256):
            expected.extend([(0x8000, 2, 10), (0x8001, i, 10)])
        self.assertEqual(writes, expected)
        os.unlink(log)
        selection["parameters"]["battery"] = True
        job["output"] += ".blocked"
        events = self.run_cli(195, [job], env)
        self.assertEqual(events[-1]["event"], "error", events)
        self.assertFalse(os.path.exists(log))

    def test_waixing165_both_latches_rom_only(self):
        shutil.copyfile(PRODUCTION_MODULE, os.path.join(self.available, "nes.so"))
        for p, c in ((256, 256), (512, 128)):
            name = "waixing165-%d" % p
            selection = self.v3_override(p, c)
            selection["parameters"].update(mapper=165, battery=True)
            log = os.path.join(self.temp.name, name + ".writes")
            output = os.path.join(self.temp.name, name + ".nes")
            env = {"RETRODE_MOCK_NES_PRG_KIB": str(p),
                   "RETRODE_MOCK_NES_CHR_KIB": str(c),
                   "RETRODE_MOCK_NES_WRITELOG": log}
            events = self.run_cli(165, [{"command": "probe", "core": "nes",
                                        "request_id": name + "-probe"}], env)
            self.assertEqual(events[-1]["event"], "probe_result", events)
            self.assertFalse(os.path.exists(log))
            job = {"command": "read_rom", "core": "nes", "request_id": name,
                   "output": output, "selection": selection}
            events = self.run_cli(165, [job], env)
            self.assertEqual(events[-1]["event"], "result", (p, c, events))
            with io.open(output, "rb") as handle:
                actual = handle.read()
            self.assertEqual(actual[16:], fixture_rom(165, p, c)[16:])
            self.assertEqual(actual[6] & 2, 2)
            self.assertEqual(actual[7] & 12, 8)
            self.assertEqual(actual[10:12], bytes(bytearray([0x70, 6])))
            with io.open(log, "r", encoding="utf-8") as handle:
                writes = [tuple(int(v) for v in line.split())
                          for line in handle if line.strip()]
            expected = [(0xa001, 0, 10)]
            for i in range(p // 8):
                expected.extend([(0x8000, 6, 10), (0x8001, i, 10)])
            for i in range(c // 4):
                value = (i << 2) or 1
                expected.extend([(0x8000, 2, 10), (0x8001, value, 10),
                                 (0x8000, 4, 10), (0x8001, value, 10)])
            self.assertEqual(writes, expected)
            os.unlink(log)
            selection["parameters"]["battery"] = False
            job["output"] += ".blocked"
            events = self.run_cli(165, [job], env)
            self.assertEqual(events[-1]["event"], "error", events)
            self.assertFalse(os.path.exists(log))

    def test_nwc105_two_chip_and_timer(self):
        shutil.copyfile(PRODUCTION_MODULE, os.path.join(self.available, "nes.so"))
        selection = self.v3_override(256, 0)
        selection["parameters"]["mapper"] = 105
        name = "nwc105"
        output = os.path.join(self.temp.name, name + ".nes")
        log = os.path.join(self.temp.name, name + ".writes")
        env = {"RETRODE_MOCK_NES_PRG_KIB": "256",
               "RETRODE_MOCK_NES_CHR_KIB": "0",
               "RETRODE_MOCK_NES_WRITELOG": log}
        events = self.run_cli(105, [{"command": "probe", "core": "nes",
                                    "request_id": name + "-probe"}], env)
        self.assertEqual(events[-1]["event"], "probe_result", events)
        self.assertFalse(os.path.exists(log))
        job = {"command": "read_rom", "core": "nes", "request_id": name,
               "output": output, "selection": selection}
        events = self.run_cli(105, [job], env)
        self.assertEqual(events[-1]["event"], "result", events)
        with io.open(output, "rb") as handle:
            actual = handle.read()
        self.assertEqual(actual[16:], fixture_rom(105, 256, 0)[16:])
        self.assertEqual(actual[7] & 12, 8)
        self.assertEqual(actual[10:12], bytes(bytearray([7, 7])))
        with io.open(log, "r", encoding="utf-8") as handle:
            writes = [tuple(int(v) for v in line.split())
                      for line in handle if line.strip()]
        registers = [(0xa000, 0), (0xa000, 16)]
        registers.extend((0xa000, 16 | (i << 1)) for i in range(4))
        registers.extend([(0x8000, 12), (0xa000, 24)])
        registers.extend((0xe000, j | 16) for j in range(8))
        expected = [(0x8000, 128, 10)]
        for addr, value in registers:
            expected.extend((addr, (value >> i) & 1, 10) for i in range(5))
        self.assertEqual(writes, expected)
        os.unlink(log)
        selection["parameters"]["battery"] = True
        job["output"] += ".blocked"
        events = self.run_cli(105, [job], env)
        self.assertEqual(events[-1]["event"], "error", events)
        self.assertFalse(os.path.exists(log))

    def test_mindkids224_rom_only(self):
        shutil.copyfile(PRODUCTION_MODULE, os.path.join(self.available, "nes.so"))
        for p, c in ((256, 256), (1024, 0)):
            name = "mindkids224-%d" % p
            selection = self.v3_override(p, c)
            selection["parameters"].update(mapper=224, battery=True)
            log = os.path.join(self.temp.name, name + ".writes")
            output = os.path.join(self.temp.name, name + ".nes")
            env = {"RETRODE_MOCK_NES_PRG_KIB": str(p),
                   "RETRODE_MOCK_NES_CHR_KIB": str(c),
                   "RETRODE_MOCK_NES_WRITELOG": log}
            events = self.run_cli(224, [{"command": "probe", "core": "nes",
                                        "request_id": name + "-probe"}], env)
            self.assertEqual(events[-1]["event"], "probe_result", events)
            self.assertFalse(os.path.exists(log))
            job = {"command": "read_rom", "core": "nes", "request_id": name,
                   "output": output, "selection": selection}
            events = self.run_cli(224, [job], env)
            self.assertEqual(events[-1]["event"], "result", (p, c, events))
            with io.open(output, "rb") as handle:
                actual = handle.read()
            self.assertEqual(actual[16:], fixture_rom(224, p, c)[16:])
            self.assertEqual(actual[6] & 2, 2)
            self.assertEqual(actual[7] & 12, 8)
            self.assertEqual(actual[10], 0x70)
            self.assertEqual(actual[11], 0 if c else 7)
            with io.open(log, "r", encoding="utf-8") as handle:
                writes = [tuple(int(v) for v in line.split())
                          for line in handle if line.strip()]
            expected = [(0xa001, 0, 10)]
            for i in range(p // 8):
                expected.extend([(0x5000, (i & 0x70) >> 4, 10),
                                 (0x5001, 0x60, 10), (0x5002, 0, 10), (0x5003, 0, 10),
                                 (0x8000, 6, 10), (0x8001, i, 10)])
            if c:
                expected.append((0xa001, 0, 10))
                for i in range(c):
                    expected.extend([(0x5000, (i & 0x380) >> 4, 10),
                                     (0x8000, 2, 10), (0x8001, i, 10)])
            self.assertEqual(writes, expected)
            os.unlink(log)
            selection["parameters"]["battery"] = False
            job["output"] += ".blocked"
            events = self.run_cli(224, [job], env)
            self.assertEqual(events[-1]["event"], "error", events)
            self.assertFalse(os.path.exists(log))

    def test_newstar331_bank_decode(self):
        shutil.copyfile(PRODUCTION_MODULE, os.path.join(self.available, "nes.so"))
        for p, c in ((128, 128), (256, 512), (512, 256), (512, 512)):
            name = "newstar331-%d-%d" % (p, c)
            selection = self.v3_override(p, c)
            selection["parameters"]["mapper"] = 331
            output = os.path.join(self.temp.name, name + ".nes")
            log = os.path.join(self.temp.name, name + ".writes")
            env = {"RETRODE_MOCK_NES_PRG_KIB": str(p),
                   "RETRODE_MOCK_NES_CHR_KIB": str(c),
                   "RETRODE_MOCK_NES_WRITELOG": log}
            events = self.run_cli(331, [{"command": "probe", "core": "nes",
                                        "request_id": name + "-probe"}], env)
            self.assertEqual(events[-1]["event"], "probe_result", events)
            self.assertFalse(os.path.exists(log))
            job = {"command": "read_rom", "core": "nes", "request_id": name,
                   "output": output, "selection": selection}
            events = self.run_cli(331, [job], env)
            self.assertEqual(events[-1]["event"], "result", (p, c, events))
            with io.open(output, "rb") as handle:
                actual = handle.read()
            self.assertEqual(actual[16:], fixture_rom(331, p, c)[16:])
            self.assertEqual(actual[7] & 12, 8)
            self.assertEqual(actual[8], 1)
            with io.open(log, "r", encoding="utf-8") as handle:
                writes = [tuple(int(v) for v in line.split())
                          for line in handle if line.strip()]
            expected = []
            for i in range(p // 16):
                expected.extend([(0xe000, i >> 3, 10), (0xa000, i & 7, 10)])
            for i in range(c // 4):
                expected.extend([(0xe000, i >> 5, 10), (0xa000, (i & 31) << 3, 10)])
            self.assertEqual([(a & 0xe000, v, mode) for a, v, mode in writes], expected)
            os.unlink(log)
            selection["parameters"]["battery"] = True
            job["output"] += ".blocked"
            events = self.run_cli(331, [job], env)
            self.assertEqual(events[-1]["event"], "error", events)
            self.assertFalse(os.path.exists(log))
            selection["parameters"].update(battery=False, submapper=1)
            events = self.run_cli(331, [job], env)
            self.assertEqual(events[-1]["event"], "error", events)
            self.assertFalse(os.path.exists(log))

    def test_kaiser175_and_ce246_rom_only(self):
        shutil.copyfile(PRODUCTION_MODULE, os.path.join(self.available, "nes.so"))
        for mapper, p, c, battery in ((175, 256, 128, False), (246, 512, 512, True)):
            name = "kaiser-ce-%d" % mapper
            selection = self.v3_override(p, c)
            selection["parameters"].update(mapper=mapper, battery=battery)
            log = os.path.join(self.temp.name, name + ".writes")
            output = os.path.join(self.temp.name, name + ".nes")
            env = {"RETRODE_MOCK_NES_PRG_KIB": str(p),
                   "RETRODE_MOCK_NES_CHR_KIB": str(c),
                   "RETRODE_MOCK_NES_WRITELOG": log}
            events = self.run_cli(mapper, [{"command": "probe", "core": "nes",
                                           "request_id": name + "-probe"}], env)
            self.assertEqual(events[-1]["event"], "probe_result", events)
            self.assertFalse(os.path.exists(log))
            job = {"command": "read_rom", "core": "nes", "request_id": name,
                   "output": output, "selection": selection}
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "result", (mapper, events))
            with io.open(output, "rb") as handle:
                actual = handle.read()
            self.assertEqual(actual[16:], fixture_rom(mapper, p, c)[16:])
            with io.open(log, "r", encoding="utf-8") as handle:
                writes = [tuple(int(v) for v in line.split())
                          for line in handle if line.strip()]
            if mapper == 175:
                self.assertEqual(writes, [(0xa000, i, 10) for i in range(16)] * 2)
            else:
                self.assertEqual(actual[6] & 2, 2)
                self.assertEqual(actual[7] & 12, 8)
                self.assertEqual(actual[10], 0x50)
                self.assertEqual(writes, [(0x6000, i, 10) for i in range(64)] +
                    [(0x6004 + (i & 3), i, 10) for i in range(256)])
            os.unlink(log)
            selection["parameters"]["battery"] = not battery
            job["output"] += ".blocked"
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "error", (mapper, events))
            self.assertFalse(os.path.exists(log))

    def test_jy35_racermate_and_waixing245_rom_only(self):
        shutil.copyfile(PRODUCTION_MODULE, os.path.join(self.available, "nes.so"))
        for mapper, p, c in ((35, 512, 256), (168, 64, 0),
                             (245, 512, 0), (245, 1024, 0)):
            name = "rom-only-%d-%d" % (mapper, p)
            selection = self.v3_override(p, c)
            selection["parameters"].update(mapper=mapper, battery=True)
            log = os.path.join(self.temp.name, name + ".writes")
            env = {"RETRODE_MOCK_NES_PRG_KIB": str(p),
                   "RETRODE_MOCK_NES_CHR_KIB": str(c),
                   "RETRODE_MOCK_NES_WRITELOG": log}
            events = self.run_cli(mapper, [{"command": "probe", "core": "nes",
                                           "request_id": name + "-probe"}], env)
            self.assertEqual(events[-1]["event"], "probe_result", events)
            self.assertFalse(os.path.exists(log))
            job = {"command": "read_rom", "core": "nes", "request_id": name,
                   "output": os.path.join(self.temp.name, name + ".nes"),
                   "selection": selection}
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "result", (mapper, p, events))
            with io.open(job["output"], "rb") as handle:
                actual = handle.read()
            self.assertEqual(actual[16:], fixture_rom(mapper, p, c)[16:])
            self.assertEqual(actual[6] & 2, 2)
            self.assertEqual(actual[7] & 12, 8)
            with io.open(log, "r", encoding="utf-8") as handle:
                writes = [tuple(int(v) for v in line.split()) for line in handle]
            if mapper == 168:
                self.assertEqual(writes, [(0x8000, i << 6, 10) for i in range(4)])
                self.assertEqual(actual[11], 0x99)
            elif mapper == 245:
                expected = []
                for i in range(p // 8):
                    if i % 64 == 0:
                        outer = 2 if i else 0
                        expected.extend([(0x8000, 0, 10), (0x8001, outer, 10),
                                         (0x8000, 1, 10), (0x8001, outer, 10)])
                    expected.extend([(0x8000, 6, 10), (0x8001, i & 63, 10)])
                self.assertEqual(writes, expected)
                self.assertEqual(actual[10:12], bytes(bytearray([0x70, 7])))
            else:
                expected = [(0xd000, 2, 10)]
                for i in range(p // 8):
                    expected.extend([(0xd003, 0x20, 10), (0x8000, i, 10)])
                expected.append((0xd000, 2, 10))
                for i in range(c // 8):
                    expected.extend([(0xd003, 0x20, 10), (0x9000, i, 10)])
                self.assertEqual(writes, expected)
            os.unlink(log)
            for params in ({"battery": False}, {"battery": True, "submapper": 1}):
                selection["parameters"].update(params)
                job["output"] += ".blocked"
                events = self.run_cli(mapper, [job], env)
                self.assertEqual(events[-1]["event"], "error", events)
                self.assertFalse(os.path.exists(log))

    def test_txc_cnrom_protection_and_starversus(self):
        shutil.copyfile(PRODUCTION_MODULE, os.path.join(self.available, "nes.so"))
        for mapper, sub, p, c in ((36, 0, 64, 64), (36, 0, 128, 128),
                                  (185, 4, 16, 8), (185, 5, 32, 8),
                                  (185, 6, 32, 8), (185, 7, 16, 8),
                                  (399, 1, 128, 0)):
            name = "txc-cnrom-star-%d-%d-%d" % (mapper, sub, p)
            selection = self.v3_override(p, c)
            selection["parameters"].update(mapper=mapper, submapper=sub)
            output = os.path.join(self.temp.name, name + ".nes")
            log = os.path.join(self.temp.name, name + ".writes")
            env = {"RETRODE_MOCK_NES_PRG_KIB": str(p),
                   "RETRODE_MOCK_NES_CHR_KIB": str(c),
                   "RETRODE_MOCK_NES_SUBMAPPER": str(sub),
                   "RETRODE_MOCK_NES_WRITELOG": log}
            events = self.run_cli(mapper, [{"command": "probe", "core": "nes",
                                           "request_id": name + "-probe"}], env)
            self.assertEqual(events[-1]["event"], "probe_result", events)
            self.assertFalse(os.path.exists(log))
            job = {"command": "read_rom", "core": "nes", "request_id": name,
                   "output": output, "selection": selection}
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "result", (mapper, sub, events))
            with io.open(output, "rb") as handle:
                actual = handle.read()
            self.assertEqual(actual[16:], fixture_rom(mapper, p, c)[16:])
            with io.open(log, "r", encoding="utf-8") as handle:
                writes = [tuple(int(v) for v in line.split()) for line in handle]
            self.assertTrue(all(mode == 10 for addr, value, mode in writes))
            if mapper == 36:
                expected = []
                for i in range(p // 32):
                    expected.extend([0xffa0+i, 0x4101, 0x4102, 0x4103,
                                     0x4100, 0x4103, 0xffff])
                expected.extend([0x4200] * (c // 8))
                self.assertEqual([addr for addr, v, mode in writes], expected)
            elif mapper == 185:
                self.assertEqual(len(writes), 1)
                self.assertGreaterEqual(writes[0][0], 0x8000)
                self.assertEqual(writes[0][1] & 3, sub - 4)
            else:
                self.assertEqual(writes, [(0xe001, i, 10) for i in range(8)])
                self.assertEqual(actual[11], 9)
            os.unlink(log)
            selection["parameters"]["battery"] = True
            job["output"] += ".blocked"
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "error", events)
            self.assertFalse(os.path.exists(log))
            if mapper in (185, 399):
                selection["parameters"].update(battery=False, submapper=0)
                job["output"] += ".unknown"
                events = self.run_cli(mapper, [job], env)
                self.assertEqual(events[-1]["event"], "error", events)
                self.assertFalse(os.path.exists(log))

    def test_lz93d50_battery_rom_only(self):
        shutil.copyfile(PRODUCTION_MODULE, os.path.join(self.available, "nes.so"))
        for mapper, p, c in ((153, 512, 0), (159, 128, 128), (159, 256, 256)):
            name = "bandai-rom-only-%d-%d" % (mapper, p)
            selection = self.v3_override(p, c)
            selection["parameters"].update(mapper=mapper, battery=True)
            output = os.path.join(self.temp.name, name + ".nes")
            log = os.path.join(self.temp.name, name + ".writes")
            env = {"RETRODE_MOCK_NES_PRG_KIB": str(p),
                   "RETRODE_MOCK_NES_CHR_KIB": str(c),
                   "RETRODE_MOCK_NES_WRITELOG": log}
            events = self.run_cli(mapper, [{"command": "probe", "core": "nes",
                                           "request_id": name + "-probe"}], env)
            self.assertEqual(events[-1]["event"], "probe_result", events)
            self.assertFalse(os.path.exists(log))
            job = {"command": "read_rom", "core": "nes", "request_id": name,
                   "output": output, "selection": selection}
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "result", (mapper, p, c, events))
            with io.open(output, "rb") as handle:
                actual = handle.read()
            self.assertEqual(actual[16:], fixture_rom(mapper, p, c)[16:])
            self.assertEqual(actual[6] & 2, 2)
            self.assertEqual(actual[7] & 12, 8)
            self.assertEqual(actual[10], 0x70 if mapper == 153 else 0x10)
            with io.open(log, "r", encoding="utf-8") as handle:
                writes = [tuple(int(v) for v in line.split()) for line in handle]
            expected = []
            for i in range(p // 16):
                if mapper == 153:
                    expected.extend((0x8000 + reg, i >> 4, 10) for reg in range(4))
                expected.append((0x8008, i & 15, 10))
            if mapper == 159:
                expected.extend((0x8000, i, 10) for i in range(c))
            self.assertEqual(writes, expected)
            os.unlink(log)
            for params in ({"battery": False}, {"battery": True, "submapper": 1}):
                selection["parameters"].update(params)
                job["output"] += ".blocked"
                events = self.run_cli(mapper, [job], env)
                self.assertEqual(events[-1]["event"], "error", events)
                self.assertFalse(os.path.exists(log))
            # The exception must not allow a mismatched known battery
            # fingerprint (here a synthetic MMC1 catalog match).
            selection["parameters"].update(battery=True, submapper=0)
            job["output"] += ".wrong-board"
            wrong = dict(env, RETRODE_MOCK_NES_BATTERY_PROBE="1")
            events = self.run_cli(mapper, [job], wrong)
            self.assertEqual(events[-1]["event"], "error", events)
            self.assertFalse(os.path.exists(log))

    def test_tec9719_ing022_and_bmc830134c(self):
        shutil.copyfile(PRODUCTION_MODULE, os.path.join(self.available, "nes.so"))
        for mapper, p, c in ((126, 128, 128), (126, 512, 512),
                             (422, 512, 512), (534, 128, 128),
                             (534, 512, 512), (315, 128, 128),
                             (315, 256, 256)):
            name = "tec-ing-bmc-%d-%d" % (mapper, p)
            selection = self.v3_override(p, c)
            selection["parameters"]["mapper"] = mapper
            output = os.path.join(self.temp.name, name + ".nes")
            log = os.path.join(self.temp.name, name + ".writes")
            env = {"RETRODE_MOCK_NES_PRG_KIB": str(p),
                   "RETRODE_MOCK_NES_CHR_KIB": str(c),
                   "RETRODE_MOCK_NES_WRITELOG": log}
            events = self.run_cli(mapper, [{"command": "probe", "core": "nes",
                                           "request_id": name + "-probe"}], env)
            self.assertEqual(events[-1]["event"], "probe_result", events)
            self.assertFalse(os.path.exists(log))
            job = {"command": "read_rom", "core": "nes", "request_id": name,
                   "output": output, "selection": selection}
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "result", (mapper, p, c, events))
            with io.open(output, "rb") as handle:
                actual = handle.read()
            self.assertEqual(actual[16:], fixture_rom(mapper, p, c)[16:], (mapper, p, c))
            with io.open(log, "r", encoding="utf-8") as handle:
                writes = [tuple(int(v) for v in line.split()) for line in handle]
            expected = []
            for chr_phase, banks in ((False, p // 8), (True, c)):
                expected.append((0xa001, 0x80, 10))
                if mapper != 315:
                    expected.append((0x6803, 0, 10))
                for i in range(banks):
                    if mapper == 315:
                        outer = (((i & 0x100) >> 8) | ((i & 0x80) >> 6) |
                                 ((i & 0x40) >> 3)) if chr_phase else (2 * (i // 16))
                    elif not chr_phase:
                        outer = ((i & 0x300) >> 4) | ((i & 0x70) >> 4)
                    elif mapper == 126:
                        outer = (((i & 0x200) >> 5) | ((i & 0x100) >> 3)) ^ 0x20
                    else:
                        outer = (i & 0x380) >> 4
                    expected.extend([(0x6800, outer, 10),
                                     (0x8000, 2 if chr_phase else 6, 10),
                                     (0x8001, i & 255, 10)])
            self.assertEqual(writes, expected)
            os.unlink(log)
            for params in ({"battery": True}, {"battery": False, "submapper": 1}):
                selection["parameters"].update(params)
                job["output"] += ".blocked"
                events = self.run_cli(mapper, [job], env)
                self.assertEqual(events[-1]["event"], "error", events)
                self.assertFalse(os.path.exists(log))

    def test_jy91_pegasus_and_jy122(self):
        shutil.copyfile(PRODUCTION_MODULE, os.path.join(self.available, "nes.so"))
        for mapper, p, c in ((91, 128, 32), (91, 128, 512), (104, 1280, 0),
                             (122, 32, 32)):
            name = "jy-pegasus-%d-%d" % (mapper, c)
            selection = self.v3_override(p, c)
            selection["parameters"]["mapper"] = mapper
            output = os.path.join(self.temp.name, name + ".nes")
            log = os.path.join(self.temp.name, name + ".writes")
            env = {"RETRODE_MOCK_NES_PRG_KIB": str(p),
                   "RETRODE_MOCK_NES_CHR_KIB": str(c),
                   "RETRODE_MOCK_NES_WRITELOG": log}
            events = self.run_cli(mapper, [{"command": "probe", "core": "nes",
                                           "request_id": name + "-probe"}], env)
            self.assertEqual(events[-1]["event"], "probe_result", events)
            self.assertFalse(os.path.exists(log))
            job = {"command": "read_rom", "core": "nes", "request_id": name,
                   "output": output, "selection": selection}
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "result", (mapper, p, c, events))
            with io.open(output, "rb") as handle:
                actual = handle.read()
            self.assertEqual(actual[16:], fixture_rom(mapper, p, c)[16:])
            with io.open(log, "r", encoding="utf-8") as handle:
                writes = [tuple(int(v) for v in line.split()) for line in handle]
            if mapper == 91:
                expected = []
                for i in range(p // 8):
                    expected.extend([0x8000, 0x7000])
                for i in range(c // 2):
                    expected.extend([0x8000, 0x6000])
                self.assertEqual([addr for addr, v, mode in writes], expected)
                self.assertEqual([v for addr, v, mode in writes if addr == 0x7000],
                                 list(range(p // 8)))
                self.assertEqual([v for addr, v, mode in writes if addr == 0x6000],
                                 list(range(c // 2)))
            elif mapper == 104:
                expected = []
                for i in range(80):
                    expected.extend([(0x8000, i >> 4), (0xc000, i & 15)])
                self.assertEqual([(addr & 0xc000, v) for addr, v, mode in writes], expected)
            else:
                self.assertEqual([v for addr, v, mode in writes], list(range(8)))
                self.assertTrue(all(addr >= 0x8000 and not (addr & 1)
                                    for addr, v, mode in writes))
            self.assertTrue(all(mode == 10 for addr, v, mode in writes))
            os.unlink(log)
            selection["parameters"]["battery"] = True
            job["output"] += ".blocked"
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "error", events)
            self.assertFalse(os.path.exists(log))

    def test_kaiser_vrc_pal_and_multicart_380_396(self):
        shutil.copyfile(PRODUCTION_MODULE, os.path.join(self.available, "nes.so"))
        for mapper, sub, p, c in ((142, 0, 128, 0), (272, 0, 128, 128),
                                  (380, 0, 512, 0), (396, 0, 256, 0),
                                  (396, 1, 256, 0)):
            name = "kaiser-vrc-multicart-%d-%d" % (mapper, sub)
            selection = self.v3_override(p, c)
            selection["parameters"].update(mapper=mapper, submapper=sub)
            output = os.path.join(self.temp.name, name + ".nes")
            log = os.path.join(self.temp.name, name + ".writes")
            env = {"RETRODE_MOCK_NES_PRG_KIB": str(p),
                   "RETRODE_MOCK_NES_CHR_KIB": str(c),
                   "RETRODE_MOCK_NES_SUBMAPPER": str(sub),
                   "RETRODE_MOCK_NES_WRITELOG": log}
            events = self.run_cli(mapper, [{"command": "probe", "core": "nes",
                                           "request_id": name + "-probe"}], env)
            self.assertEqual(events[-1]["event"], "probe_result", events)
            self.assertFalse(os.path.exists(log))
            job = {"command": "read_rom", "core": "nes", "request_id": name,
                   "output": output, "selection": selection}
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "result", (mapper, sub, events))
            with io.open(output, "rb") as handle:
                actual = handle.read()
            self.assertEqual(actual[16:], fixture_rom(mapper, p, c)[16:])
            with io.open(log, "r", encoding="utf-8") as handle:
                writes = [tuple(int(v) for v in line.split()) for line in handle]
            if mapper == 142:
                expected = []
                for i in range(16):
                    expected.extend([(0xe000, 1, 10), (0xf000, i, 10)])
                self.assertEqual(writes, expected)
            elif mapper == 272:
                expected = [(0x8000, i, 10) for i in range(16)] + [(0x8000, 15, 10)]
                for i in range(128):
                    expected.extend([(0xb000, i & 15, 10), (0xb001, i >> 4, 10)])
                self.assertEqual(writes, expected)
            elif mapper == 380:
                self.assertEqual([addr for addr, value, mode in writes],
                                 [0xf201 + i * 4 for i in range(32)])
                self.assertTrue(all(mode == 10 for addr, value, mode in writes))
            else:
                expected = []
                for i in range(16):
                    expected.extend([(0xa000, i >> 3, 10), (0x8000, i & 7, 10)])
                self.assertEqual([(addr & 0xe000, value, mode) for addr, value, mode in writes],
                                 expected)
                self.assertEqual(actual[11], 7)
            os.unlink(log)
            selection["parameters"]["battery"] = True
            job["output"] += ".blocked"
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "error", events)
            self.assertFalse(os.path.exists(log))

    def test_malee_realtec_and_ntd03(self):
        shutil.copyfile(PRODUCTION_MODULE, os.path.join(self.available, "nes.so"))
        for mapper, p, c in ((55, 48, 8), (236, 128, 64), (236, 256, 128),
                             (236, 512, 0), (290, 128, 64), (290, 512, 256)):
            name = "malee-realtec-ntd03-%d-%d" % (mapper, p)
            selection = self.v3_override(p, c)
            selection["parameters"]["mapper"] = mapper
            output = os.path.join(self.temp.name, name + ".nes")
            log = os.path.join(self.temp.name, name + ".writes")
            env = {"RETRODE_MOCK_NES_PRG_KIB": str(p),
                   "RETRODE_MOCK_NES_CHR_KIB": str(c),
                   "RETRODE_MOCK_NES_WRITELOG": log}
            events = self.run_cli(mapper, [{"command": "probe", "core": "nes",
                                           "request_id": name + "-probe"}], env)
            self.assertEqual(events[-1]["event"], "probe_result", events)
            self.assertFalse(os.path.exists(log))
            job = {"command": "read_rom", "core": "nes", "request_id": name,
                   "output": output, "selection": selection}
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "result", (mapper, p, c, events))
            with io.open(output, "rb") as handle:
                actual = handle.read()
            expected = fixture_rom(mapper, p, c)
            if mapper == 55:
                self.assertEqual(actual[16:], expected[16:16+32768] +
                                 expected[16+32768:16+34816] * 8 +
                                 expected[16+49152:])
                self.assertEqual(actual[4], 3)
                self.assertEqual(actual[10], 5)
                self.assertFalse(os.path.exists(log))
            else:
                self.assertEqual(actual[16:], expected[16:])
                with io.open(log, "r", encoding="utf-8") as handle:
                    writes = [tuple(int(v) for v in line.split()) for line in handle]
                addresses = []
                if mapper == 236:
                    for i in range(p // 16):
                        addresses.extend([0x8000 | ((i & 0x38) >> 3),
                                          0xc030 | (i & 0x0f if c else i & 7)])
                    addresses.extend(0x8000 | i for i in range(c // 8))
                else:
                    addresses.extend(0x8080 | ((i << 10) & 0x7800) |
                                     ((i << 6) & 0x40) for i in range(p // 16))
                    addresses.extend(0x8000 | ((i << 5) & 0x300) |
                                     (i & 7) for i in range(c // 8))
                self.assertEqual([addr for addr, value, mode in writes], addresses)
                self.assertTrue(all(mode == 10 for addr, value, mode in writes))
                os.unlink(log)
            selection["parameters"]["battery"] = True
            job["output"] += ".blocked"
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "error", events)
            self.assertFalse(os.path.exists(log))

    def test_caltron_waixing_and_nanjing(self):
        shutil.copyfile(PRODUCTION_MODULE, os.path.join(self.available, "nes.so"))
        for mapper, p, c in ((41, 256, 128), (162, 1024, 0), (162, 2048, 0),
                             (163, 1024, 0), (163, 2048, 0)):
            name = "caltron-waixing-nanjing-%d-%d" % (mapper, p)
            selection = self.v3_override(p, c)
            selection["parameters"]["mapper"] = mapper
            output = os.path.join(self.temp.name, name + ".nes")
            log = os.path.join(self.temp.name, name + ".writes")
            env = {"RETRODE_MOCK_NES_PRG_KIB": str(p),
                   "RETRODE_MOCK_NES_CHR_KIB": str(c),
                   "RETRODE_MOCK_NES_WRITELOG": log}
            events = self.run_cli(mapper, [{"command": "probe", "core": "nes",
                                           "request_id": name + "-probe"}], env)
            self.assertEqual(events[-1]["event"], "probe_result", events)
            self.assertFalse(os.path.exists(log))
            job = {"command": "read_rom", "core": "nes", "request_id": name,
                   "output": output, "selection": selection}
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "result", (mapper, p, c, events))
            with io.open(output, "rb") as handle:
                actual = handle.read()
            self.assertEqual(actual[16:], fixture_rom(mapper, p, c)[16:])
            with io.open(log, "r", encoding="utf-8") as handle:
                writes = [tuple(int(v) for v in line.split()) for line in handle]
            if mapper == 41:
                expected = []
                for i in range(8):
                    expected.extend([(0x6000 + i, 0, 10)] * 2)
                self.assertEqual(writes[:16], expected)
                self.assertEqual(len(writes), 16 + 4 * (c // 8))
                for i in range(c // 8):
                    group = writes[16 + i * 4:20 + i * 4]
                    self.assertEqual(group[:2], [(0x6004 + ((i & 12) << 1), 0, 10)] * 2)
                    for addr, value, mode in group[2:]:
                        self.assertGreaterEqual(addr, 0x8000)
                        self.assertEqual((value, mode), (i & 3, 10))
            else:
                expected = [(0x5300, 7 if mapper == 162 else 4, 10)]
                for i in range(p // 32):
                    expected.extend([(0x5200, (i & 0x30) >> 4, 10),
                                     (0x5000, i & 15, 10)])
                self.assertEqual(writes, expected)
            os.unlink(log)
            selection["parameters"]["battery"] = True
            job["output"] += ".blocked"
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "error", events)
            self.assertFalse(os.path.exists(log))

    def test_tams1_fs305_and_multicart227(self):
        shutil.copyfile(PRODUCTION_MODULE, os.path.join(self.available, "nes.so"))
        for mapper, p in ((97, 256), (178, 512), (178, 1024),
                          (227, 512), (227, 1024)):
            name = "tam-fs-multicart-%d-%d" % (mapper, p)
            selection = self.v3_override(p, 0)
            selection["parameters"]["mapper"] = mapper
            output = os.path.join(self.temp.name, name + ".nes")
            log = os.path.join(self.temp.name, name + ".writes")
            env = {"RETRODE_MOCK_NES_PRG_KIB": str(p),
                   "RETRODE_MOCK_NES_CHR_KIB": "0",
                   "RETRODE_MOCK_NES_WRITELOG": log}
            events = self.run_cli(mapper, [{"command": "probe", "core": "nes",
                                           "request_id": name + "-probe"}], env)
            self.assertEqual(events[-1]["event"], "probe_result", events)
            self.assertFalse(os.path.exists(log))
            job = {"command": "read_rom", "core": "nes", "request_id": name,
                   "output": output, "selection": selection}
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "result", (mapper, p, events))
            with io.open(output, "rb") as handle:
                actual = handle.read()
            self.assertEqual(actual[16:], fixture_rom(mapper, p, 0)[16:])
            with io.open(log, "r", encoding="utf-8") as handle:
                writes = [tuple(int(v) for v in line.split()) for line in handle]
            if mapper == 97:
                self.assertEqual(writes, [(0x8000, i, 10) for i in range(16)])
            elif mapper == 178:
                expected = [(0x4800, 0, 10)]
                for i in range(0, p // 16, 2):
                    expected.extend([(0x4802, i >> 3, 10),
                                     (0x4801, i & 7, 10)] * 64)
                self.assertEqual(writes, expected)
            else:
                expected = [0x8083 | ((i & 15) << 3) | ((i & 16) << 4)
                            for i in range(p // 32)]
                self.assertEqual([addr for addr, value, mode in writes], expected)
                self.assertTrue(all(mode == 10 for addr, value, mode in writes))
            os.unlink(log)
            selection["parameters"]["battery"] = True
            job["output"] += ".blocked"
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "error", events)
            self.assertFalse(os.path.exists(log))

    def test_fds40_colordreams_and_sunsoft(self):
        shutil.copyfile(PRODUCTION_MODULE, os.path.join(self.available, "nes.so"))
        for mapper, p, c in ((40, 64, 8), (46, 128, 64), (46, 1024, 1024),
                             (93, 128, 0), (144, 128, 128)):
            name = "fds-color-sunsoft-%d-%d" % (mapper, p)
            selection = self.v3_override(p, c)
            selection["parameters"]["mapper"] = mapper
            output = os.path.join(self.temp.name, name + ".nes")
            log = os.path.join(self.temp.name, name + ".writes")
            env = {"RETRODE_MOCK_NES_PRG_KIB": str(p),
                   "RETRODE_MOCK_NES_CHR_KIB": str(c),
                   "RETRODE_MOCK_NES_WRITELOG": log}
            events = self.run_cli(mapper, [{"command": "probe", "core": "nes",
                                           "request_id": name + "-probe"}], env)
            self.assertEqual(events[-1]["event"], "probe_result", events)
            self.assertFalse(os.path.exists(log))
            job = {"command": "read_rom", "core": "nes", "request_id": name,
                   "output": output, "selection": selection}
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "result", (mapper, p, c, events))
            with io.open(output, "rb") as handle:
                actual = handle.read()
            self.assertEqual(actual[16:], fixture_rom(mapper, p, c)[16:])
            with io.open(log, "r", encoding="utf-8") as handle:
                writes = [tuple(int(v) for v in line.split()) for line in handle]
            if mapper == 40:
                self.assertEqual(writes, [(0xffff, i, 10) for i in range(8)])
            elif mapper == 46:
                expected = [(i >> 1, i & 1) for i in range(p // 32)]
                expected += [((i & 0x78) << 1, (i & 7) << 4) for i in range(c // 8)]
                self.assertEqual(len(writes), len(expected) * 2)
                for i, (outer, inner) in enumerate(expected):
                    self.assertEqual(writes[2*i], (0x6000, outer, 10))
                    addr, value, mode = writes[2*i + 1]
                    self.assertGreaterEqual(addr, 0x8000)
                    self.assertEqual((value, mode), (inner, 10))
            else:
                expected = ([i << 4 | 1 for i in range(8)] if mapper == 93 else
                            list(range(p // 32)) + [i << 4 for i in range(c // 8)])
                self.assertEqual([v for addr, v, mode in writes], expected)
                self.assertTrue(all(addr >= 0x8000 and mode == 10
                                    for addr, v, mode in writes))
            os.unlink(log)
            selection["parameters"]["battery"] = True
            job["output"] += ".blocked"
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "error", events)
            self.assertFalse(os.path.exists(log))

    def test_scrambled_mmc3_and_bs5(self):
        shutil.copyfile(PRODUCTION_MODULE, os.path.join(self.available, "nes.so"))
        for mapper, p, c in ((114, 128, 128), (114, 256, 256),
                             (182, 128, 128), (182, 256, 256), (286, 128, 64)):
            name = "scrambled-bs5-%d-%d" % (mapper, p)
            selection = self.v3_override(p, c)
            selection["parameters"]["mapper"] = mapper
            output = os.path.join(self.temp.name, name + ".nes")
            log = os.path.join(self.temp.name, name + ".writes")
            env = {"RETRODE_MOCK_NES_PRG_KIB": str(p),
                   "RETRODE_MOCK_NES_CHR_KIB": str(c),
                   "RETRODE_MOCK_NES_WRITELOG": log}
            events = self.run_cli(mapper, [{"command": "probe", "core": "nes",
                                           "request_id": name + "-probe"}], env)
            self.assertEqual(events[-1]["event"], "probe_result", events)
            self.assertFalse(os.path.exists(log))
            job = {"command": "read_rom", "core": "nes", "request_id": name,
                   "output": output, "selection": selection}
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "result", (mapper, p, c, events))
            with io.open(output, "rb") as handle:
                actual = handle.read()
            self.assertEqual(actual[16:], fixture_rom(mapper, p, c)[16:])
            with io.open(log, "r", encoding="utf-8") as handle:
                writes = [tuple(int(v) for v in line.split()) for line in handle]
            if mapper == 286:
                expected = [0xa0f0 + i for i in range(p // 8)]
                expected += [0x8000 + i for i in range(c // 2)]
                self.assertEqual([addr for addr, value, mode in writes], expected)
                self.assertTrue(all(mode == 10 for addr, value, mode in writes))
            else:
                expected = [(0x6000, 0, 10)] if mapper == 114 else []
                for i in range(p // 8):
                    expected.extend([(0xa000, 4, 10), (0xc000, i, 10)])
                for i in range(c):
                    if mapper == 114:
                        expected.append((0x6001, 0, 10))
                    expected.extend([(0xa000, 6, 10), (0xc000, i, 10)])
                self.assertEqual(writes, expected)
            os.unlink(log)
            selection["parameters"]["battery"] = True
            job["output"] += ".blocked"
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "error", events)
            self.assertFalse(os.path.exists(log))
            if mapper == 114:
                selection["parameters"].update(battery=False, submapper=1)
                job["output"] += ".other-wiring"
                events = self.run_cli(mapper, [job], env)
                self.assertEqual(events[-1]["event"], "error", events)
                self.assertFalse(os.path.exists(log))

    def test_combined_multicart_and_jaleco_edge_latches(self):
        shutil.copyfile(PRODUCTION_MODULE, os.path.join(self.available, "nes.so"))
        for mapper, p, c in ((62, 512, 256), (62, 2048, 1024),
                             (519, 64, 32), (519, 128, 64), (519, 128, 128),
                             (72, 128, 128), (92, 256, 128)):
            name = "combined-jaleco-%d-%d-%d" % (mapper, p, c)
            selection = self.v3_override(p, c)
            selection["parameters"]["mapper"] = mapper
            output = os.path.join(self.temp.name, name + ".nes")
            log = os.path.join(self.temp.name, name + ".writes")
            env = {"RETRODE_MOCK_NES_PRG_KIB": str(p),
                   "RETRODE_MOCK_NES_CHR_KIB": str(c),
                   "RETRODE_MOCK_NES_WRITELOG": log}
            events = self.run_cli(mapper, [{"command": "probe", "core": "nes",
                                           "request_id": name + "-probe"}], env)
            self.assertEqual(events[-1]["event"], "probe_result", events)
            self.assertFalse(os.path.exists(log))
            job = {"command": "read_rom", "core": "nes", "request_id": name,
                   "output": output, "selection": selection}
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "result", (mapper, p, c, events))
            with io.open(output, "rb") as handle:
                actual = handle.read()
            self.assertEqual(actual[16:], fixture_rom(mapper, p, c)[16:])
            with io.open(log, "r", encoding="utf-8") as handle:
                writes = [tuple(int(v) for v in line.split()) for line in handle]
            if mapper == 62:
                expected = [(0x8000 + i * 512 + ((i & 32) << 1), 0, 10)
                            for i in range(p // 32)]
                expected += [(0x8000 + i // 4, i & 3, 10) for i in range(c // 8)]
                self.assertEqual(writes, expected)
            elif mapper == 519:
                expected = [(0x8000 + i * 2, 0, 10) for i in range(p // 32)]
                expected += [(0x8000, i, 10) for i in range(c // 8)]
                self.assertEqual(writes, expected)
            else:
                expected = [0]
                for i in range(p // 16):
                    expected.extend([0x80 | i, i])
                expected.append(0)
                for i in range(c // 8):
                    expected.extend([0x40 | i, i])
                self.assertEqual([v for addr, v, mode in writes], expected)
                self.assertTrue(all(addr >= 0x8000 and mode == 10
                                    for addr, v, mode in writes))
            os.unlink(log)
            selection["parameters"]["battery"] = True
            job["output"] += ".blocked"
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "error", events)
            self.assertFalse(os.path.exists(log))

    def test_quattro_kaiser_and_physical_x1017(self):
        shutil.copyfile(PRODUCTION_MODULE, os.path.join(self.available, "nes.so"))
        for mapper, p, c in ((232, 256, 0), (312, 128, 0),
                             (552, 128, 128), (552, 128, 256)):
            name = "quattro-kaiser-x1017-%d-%d" % (mapper, c)
            selection = self.v3_override(p, c)
            selection["parameters"]["mapper"] = mapper
            output = os.path.join(self.temp.name, name + ".nes")
            log = os.path.join(self.temp.name, name + ".writes")
            env = {"RETRODE_MOCK_NES_PRG_KIB": str(p),
                   "RETRODE_MOCK_NES_CHR_KIB": str(c),
                   "RETRODE_MOCK_NES_WRITELOG": log}
            events = self.run_cli(mapper, [{"command": "probe", "core": "nes",
                                           "request_id": name + "-probe"}], env)
            self.assertEqual(events[-1]["event"], "probe_result", events)
            self.assertFalse(os.path.exists(log))
            job = {"command": "read_rom", "core": "nes", "request_id": name,
                   "output": output, "selection": selection}
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "result", (mapper, c, events))
            with io.open(output, "rb") as handle:
                actual = handle.read()
            self.assertEqual(actual[16:], fixture_rom(mapper, p, c)[16:])
            with io.open(log, "r", encoding="utf-8") as handle:
                writes = [tuple(int(v) for v in line.split()) for line in handle]
            if mapper == 232:
                expected = []
                for outer in range(4):
                    expected.append((0, outer << 3, 10))
                    expected.extend((0x4000, i, 10) for i in range(4))
                self.assertEqual([(addr & 0x4000, v, mode)
                                  for addr, v, mode in writes], expected)
                self.assertTrue(all(addr >= 0x8000 for addr, v, mode in writes))
            elif mapper == 312:
                self.assertEqual(writes, [(0x6000, i, 10) for i in range(8)])
                self.assertEqual(actual[11], 7)
            else:
                expected = [(0x7efa, int(format(i, "06b")[::-1], 2), 10)
                            for i in range(p // 8)]
                expected.append((0x7ef6, 0, 10))
                for i in range(0, c // 2, 2):
                    expected.extend([(0x7ef0, i << 1, 10), (0x7ef1, (i + 1) << 1, 10)])
                self.assertEqual(writes, expected)
                self.assertEqual(actual[8], 2)
                self.assertEqual(actual[10], 7)
            os.unlink(log)
            selection["parameters"]["battery"] = True
            job["output"] += ".blocked"
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "error", events)
            self.assertFalse(os.path.exists(log))
            if mapper == 232:
                selection["parameters"].update(battery=False, submapper=1)
                job["output"] += ".swapped"
                events = self.run_cli(mapper, [job], env)
                self.assertEqual(events[-1]["event"], "error", events)
                self.assertFalse(os.path.exists(log))

    def test_ntdec_hp898f_and_inx_outer_latches(self):
        shutil.copyfile(PRODUCTION_MODULE, os.path.join(self.available, "nes.so"))
        for mapper, p, c in ((261, 256, 128), (319, 128, 64), (470, 1024, 0)):
            name = "multicart-outer-%d" % mapper
            selection = self.v3_override(p, c)
            selection["parameters"]["mapper"] = mapper
            output = os.path.join(self.temp.name, name + ".nes")
            log = os.path.join(self.temp.name, name + ".writes")
            env = {"RETRODE_MOCK_NES_PRG_KIB": str(p),
                   "RETRODE_MOCK_NES_CHR_KIB": str(c),
                   "RETRODE_MOCK_NES_WRITELOG": log}
            events = self.run_cli(mapper, [{"command": "probe", "core": "nes",
                                           "request_id": name + "-probe"}], env)
            self.assertEqual(events[-1]["event"], "probe_result", events)
            self.assertFalse(os.path.exists(log))
            job = {"command": "read_rom", "core": "nes", "request_id": name,
                   "output": output, "selection": selection}
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "result", (mapper, events))
            with io.open(output, "rb") as handle:
                actual = handle.read()
            self.assertEqual(actual[16:], fixture_rom(mapper, p, c)[16:])
            self.assertEqual(actual[7] & 12, 8)
            self.assertEqual(actual[8], mapper >> 8)
            with io.open(log, "r", encoding="utf-8") as handle:
                writes = [tuple(int(v) for v in line.split()) for line in handle]
            if mapper == 261:
                expected = [0xf000 + ((i & 14) << 6) + ((i & 1) << 5)
                            for i in range(p // 16)]
                expected += [0xf000 + i for i in range(c // 8)]
                self.assertEqual([addr for addr, value, mode in writes], expected)
                self.assertTrue(all(mode == 10 for addr, value, mode in writes))
            elif mapper == 319:
                expected = [(0x6004, 0x40 | (i << 3), 10) for i in range(p // 32)]
                expected += [(0x6000, i << 4, 10) for i in range(c // 8)]
                self.assertEqual(writes, expected)
            else:
                self.assertEqual(actual[11], 7)
                self.assertEqual(len(writes), 2 * (p // 32))
                for i in range(p // 32):
                    self.assertEqual(writes[2*i], (0x5000, i >> 3, 10))
                    addr, value, mode = writes[2*i + 1]
                    self.assertGreaterEqual(addr, 0x8000)
                    self.assertEqual((value, mode), (i & 7, 10))
            os.unlink(log)
            selection["parameters"]["battery"] = True
            job["output"] += ".blocked"
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "error", events)
            self.assertFalse(os.path.exists(log))

    def test_bnrom_study_and_oeka_latches(self):
        shutil.copyfile(PRODUCTION_MODULE, os.path.join(self.available, "nes.so"))
        for mapper, sub, p in ((34, 2, 64), (34, 2, 128),
                               (39, 0, 1024), (96, 0, 128)):
            name = "prg-latch-%d-%d" % (mapper, p)
            selection = self.v3_override(p, 0)
            selection["parameters"].update(mapper=mapper, submapper=sub)
            output = os.path.join(self.temp.name, name + ".nes")
            log = os.path.join(self.temp.name, name + ".writes")
            env = {"RETRODE_MOCK_NES_PRG_KIB": str(p),
                   "RETRODE_MOCK_NES_CHR_KIB": "0",
                   "RETRODE_MOCK_NES_WRITELOG": log}
            events = self.run_cli(mapper, [{"command": "probe", "core": "nes",
                                           "request_id": name + "-probe"}], env)
            self.assertEqual(events[-1]["event"], "probe_result", events)
            self.assertFalse(os.path.exists(log))
            job = {"command": "read_rom", "core": "nes", "request_id": name,
                   "output": output, "selection": selection}
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "result", (mapper, p, events))
            with io.open(output, "rb") as handle:
                actual = handle.read()
            self.assertEqual(actual[16:], fixture_rom(mapper, p, 0)[16:])
            with io.open(log, "r", encoding="utf-8") as handle:
                writes = [tuple(int(v) for v in line.split()) for line in handle]
            self.assertEqual([v for addr, v, mode in writes], list(range(p // 32)))
            self.assertTrue(all(addr >= 0x8000 and mode == 10
                                for addr, v, mode in writes))
            if mapper == 34:
                self.assertEqual(actual[8], 0x20)
                self.assertEqual(actual[11], 7)
            if mapper == 96:
                self.assertEqual(actual[7] & 12, 8)
                self.assertEqual(actual[11], 9)
                self.assertEqual(actual[6] & 9, 1)
            os.unlink(log)
            selection["parameters"]["battery"] = True
            job["output"] += ".blocked"
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "error", events)
            self.assertFalse(os.path.exists(log))
            if mapper == 34:
                selection["parameters"].update(battery=False, submapper=1)
                job["output"] += ".nina"
                events = self.run_cli(mapper, [job], env)
                self.assertEqual(events[-1]["event"], "error", events)
                self.assertFalse(os.path.exists(log))

    def test_mmc3_fk23c_mrcm_gn45_profiles(self):
        shutil.copyfile(PRODUCTION_MODULE, os.path.join(self.available, "nes.so"))
        for mapper, sub, p, c in ((176, 0, 256, 128), (176, 0, 512, 512),
                                  (196, 1, 128, 256), (196, 2, 128, 128),
                                  (366, 0, 512, 512)):
            name = "mmc3-variant-%d-%d-%d" % (mapper, sub, p)
            selection = self.v3_override(p, c)
            selection["parameters"].update(mapper=mapper, submapper=sub)
            output = os.path.join(self.temp.name, name + ".nes")
            log = os.path.join(self.temp.name, name + ".writes")
            env = {"RETRODE_MOCK_NES_PRG_KIB": str(p),
                   "RETRODE_MOCK_NES_CHR_KIB": str(c),
                   "RETRODE_MOCK_NES_SUBMAPPER": str(sub),
                   "RETRODE_MOCK_NES_WRITELOG": log}
            events = self.run_cli(mapper, [{"command": "probe", "core": "nes",
                                           "request_id": name + "-probe"}], env)
            self.assertEqual(events[-1]["event"], "probe_result", events)
            self.assertFalse(os.path.exists(log))
            job = {"command": "read_rom", "core": "nes", "request_id": name,
                   "output": output, "selection": selection}
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "result", (mapper, sub, events))
            with io.open(output, "rb") as handle:
                actual = handle.read()
            self.assertEqual(actual[16:], fixture_rom(mapper, p, c)[16:])
            with io.open(log, "r", encoding="utf-8") as handle:
                writes = [tuple(int(v) for v in line.split()) for line in handle]
            expected = []
            for chr_phase, banks in ((False, p // 8), (True, c)):
                if mapper != 196:
                    expected.append((0xa001, 0, 10))
                if mapper == 176:
                    expected.extend([(0x5ff3, 0, 10), (0x5ff0, 1, 10)])
                for i in range(banks):
                    if mapper == 176:
                        expected.append((0x5ff2, (i & 0x700) >> 3, 10)
                                        if chr_phase else (0x5ff1, (i & 0xe0) >> 1, 10))
                    elif mapper == 366:
                        expected.append((0x6800 + (((i & 0x380) >> 3)
                                                 if chr_phase else (i & 0x70)), i & 255, 10))
                    port = (0x8002 if sub == 1 else 0x8004) if mapper == 196 else 0x8001
                    expected.extend([(0x8000, 2 if chr_phase else 6, 10),
                                     (port, i & 255, 10)])
            self.assertEqual(writes, expected)
            os.unlink(log)
            selection["parameters"]["battery"] = True
            job["output"] += ".blocked"
            events = self.run_cli(mapper, [job], env)
            self.assertEqual(events[-1]["event"], "error", events)
            self.assertFalse(os.path.exists(log))
            if mapper == 196:
                selection["parameters"].update(battery=False, submapper=3)
                job["output"] += ".other-variant"
                events = self.run_cli(mapper, [job], env)
                self.assertEqual(events[-1]["event"], "error", events)
                self.assertFalse(os.path.exists(log))

    def test_smd133_outer_register_windows_and_nes2_header(self):
        shutil.copyfile(PRODUCTION_MODULE, os.path.join(self.available, "nes.so"))
        for sub, window in ((0, 0x6000), (1, 0x5000)):
            selection = self.v3_override(512, 0)
            selection["parameters"].update(mapper=268, submapper=sub)
            name = "smd133-%d" % sub
            output = os.path.join(self.temp.name, name + ".nes")
            log = os.path.join(self.temp.name, name + ".writes")
            env = {"RETRODE_MOCK_NES_SUBMAPPER": str(sub),
                   "RETRODE_MOCK_NES_WRITELOG": log}
            probe = self.run_cli(268, [{"command": "probe", "core": "nes",
                                        "request_id": name + "-probe"}], env)[-1]
            self.assertEqual(probe["event"], "probe_result", probe)
            self.assertFalse(os.path.exists(log))
            auto = {"version": 1, "schema_id": "nes-layout-v1", "mode": "auto"}
            job = {"command": "read_rom", "core": "nes", "request_id": name,
                   "output": output, "selection": auto}
            events = self.run_cli(268, [job], env)
            self.assertEqual(events[-1]["event"], "error", events)
            self.assertFalse(os.path.exists(log))
            job["selection"] = selection
            events = self.run_cli(268, [job], env)
            result = events[-1]
            self.assertEqual(result["event"], "result", events)
            self.assertFalse(result["verified"])
            self.assertEqual(result["bytes_written"], 524304)
            self.assertEqual(result["read_configuration"]["mapper"], 268)
            self.assertEqual(result["read_configuration"]["submapper"], sub)
            with io.open(output, "rb") as handle:
                actual = handle.read()
            self.assertEqual(actual[:16], bytes(bytearray(
                [0x4e, 0x45, 0x53, 0x1a, 32, 0, 0xc0, 0x08,
                 (sub << 4) | 1, 0, 0, 12, 0, 0, 0, 0])))
            # Same synthetic PRG payload as the other mapper fixtures.
            self.assertEqual(actual[16:], fixture_rom(268, 512, 0)[16:])
            self.assertEqual(result["verification"]["actual"],
                             "%08X" % (zlib.crc32(actual[16:]) & 0xffffffff))
            with io.open(log, encoding="utf-8") as handle:
                writes = [tuple(int(v) for v in line.split()) for line in handle]
            expected = [(0xa001, 0, 10)]
            for bank in range(64):
                expected.extend([(window, bank >> 4, 10), (window + 1, 0x60, 10),
                                 (window + 2, 0, 10), (window + 3, 0, 10),
                                 (0x8000, 6, 10), (0x8001, bank, 10)])
            self.assertEqual(writes, expected)

    def test_metal_storm_detects_and_dumps_with_auto_selection(self):
        shutil.copyfile(PRODUCTION_MODULE, os.path.join(self.available, "nes.so"))
        log = os.path.join(self.temp.name, "metal-storm.writes")
        env = {"RETRODE_MOCK_NES_METAL_STORM": "1",
               "RETRODE_MOCK_NES_WRITELOG": log}
        probe = {"command": "probe", "core": "nes", "request_id": "metal-probe"}
        info = self.run_cli(268, [probe], env)[-1]
        self.assertEqual(info["event"], "probe_result", info)
        self.assertEqual(info["title"], "Metal Storm (World) (Retro-Bit)")
        self.assertEqual(info["mapping"], "smd133")
        self.assertEqual(info["probe_fingerprints"], {
            "cpu_8000_crc32": "0E94BBA9", "cpu_e000_crc32": "B2AA7578"})
        self.assertFalse(info["selection_required"])
        self.assertEqual(info["size_bytes"], 524304)
        self.assertTrue(info["candidates"][0]["read_supported"])
        self.assertEqual(info["candidates"][0]["payload_crc32_expected"], "1BE6552C")
        self.assertFalse(os.path.exists(log))
        bad = self.run_cli(268, [probe], dict(env, RETRODE_MOCK_NES_METAL_STORM_BAD_PROBE="1"))[-1]
        self.assertNotEqual(bad["title"], info["title"])
        self.assertFalse(os.path.exists(log))
        job = {"command": "read_rom", "core": "nes", "request_id": "metal-auto",
               "output": os.path.join(self.temp.name, "metal.nes"),
               "selection": {"version": 1, "schema_id": "nes-layout-v1", "mode": "auto"}}
        result = self.run_cli(268, [job], env)[-1]
        self.assertEqual(result["event"], "result", result)
        self.assertTrue(result["verified"], result)
        self.assertEqual(result["identity"]["title"], info["title"])
        self.assertEqual(result["verification"]["expected"], "1BE6552C")
        self.assertEqual(result["verification"]["actual"], "1BE6552C")
        with io.open(job["output"], "rb") as handle:
            data = handle.read()
        self.assertEqual(len(data), 524304)
        self.assertEqual(data[:16], bytes(bytearray(
            [0x4e, 0x45, 0x53, 0x1a, 32, 0, 0xc0, 0x08,
             1, 0, 0, 12, 0, 0, 0, 1])))
        self.assertEqual(zlib.crc32(data[16:]) & 0xffffffff, 0x1BE6552C)
        with io.open(log, encoding="utf-8") as handle:
            writes = [tuple(int(v) for v in line.split()) for line in handle]
        expected = [(0xa001, 0x80, 10)]
        for bank in range(64):
            expected.extend([(0x5000, bank >> 4, 10), (0x5001, 0x60, 10),
                             (0x6000, bank >> 4, 10), (0x6001, 0x60, 10),
                             (0x5002, 0, 10), (0x5003, 0, 10),
                             (0x6002, 0, 10), (0x6003, 0, 10),
                             (0x8000, 6, 10), (0x8001, bank, 10)])
        self.assertEqual(writes, expected)
        job["output"] = os.path.join(self.temp.name, "metal-bad.nes")
        bad = self.run_cli(268, [job], dict(env, RETRODE_MOCK_NES_METAL_STORM_BAD_CRC="1"))[-1]
        self.assertEqual(bad["event"], "result", bad)
        self.assertFalse(bad["verified"])
        self.assertEqual(bad["verification"]["status"], "mismatch")

    def test_smd133_later_revisions_and_private_upstream_cases(self):
        shutil.copyfile(PRODUCTION_MODULE, os.path.join(self.available, "nes.so"))
        for sub, window in ((2, 0x7000), (3, 0x5000),
                            (4, 0x6000), (5, 0x5000),
                            (6, 0x6000), (7, 0x5000),
                            (8, 0x6000), (9, 0x5000),
                            (10, 0x6000), (11, 0x5000)):
            p = 2048
            name = "smd133-later-%d" % sub
            selection = self.v3_override(p, 0)
            selection["parameters"].update(mapper=268, submapper=sub)
            output = os.path.join(self.temp.name, name + ".nes")
            log = os.path.join(self.temp.name, name + ".writes")
            env = {"RETRODE_MOCK_NES_SUBMAPPER": str(sub),
                   "RETRODE_MOCK_NES_PRG_KIB": str(p),
                   "RETRODE_MOCK_NES_WRITELOG": log}
            probe = self.run_cli(268, [{"command": "probe", "core": "nes",
                                        "request_id": name + "-probe"}], env)[-1]
            self.assertEqual(probe["event"], "probe_result", probe)
            self.assertFalse(os.path.exists(log))
            job = {"command": "read_rom", "core": "nes", "request_id": name,
                   "output": output, "selection": selection}
            events = self.run_cli(268, [job], env)
            self.assertEqual(events[-1]["event"], "result", events)
            self.assertEqual(events[-1]["read_configuration"]["mapper"], 268)
            self.assertEqual(events[-1]["read_configuration"]["submapper"], sub)
            with io.open(output, "rb") as handle:
                actual = handle.read()
            self.assertEqual(actual[16:], fixture_rom(268, p, 0)[16:])
            self.assertEqual(actual[8], (sub << 4) | 1)
            self.assertEqual(actual[11], 11 if sub in (6, 7) else 12)
            with io.open(log, encoding="utf-8") as handle:
                writes = [tuple(int(v) for v in line.split()) for line in handle]
            expected = [(0xa001, 0, 10)]
            for bank in range(p // 8):
                r0 = (bank & 0x70) >> 4
                r1 = 0x60
                if sub <= 3:
                    r0 |= (bank & 0xc00) >> 6
                    r1 |= ((bank & 0x80) >> 4) | ((bank & 0x100) >> 6) | ((bank & 0x200) >> 8)
                elif sub <= 5:
                    r0 |= (bank & 0x180) >> 3
                elif sub <= 7:
                    r0 |= 0x80 | (8 if bank >= p // 16 else 0)
                expected.extend([(window, r0, 10), (window+1, r1, 10),
                                 (window+2, 0, 10), (window+3, 0, 10),
                                 (0x8000, 6, 10), (0x8001, bank, 10)])
            self.assertEqual(writes, expected)
            os.unlink(log)
            for params in ({"battery": True}, {"battery": False, "mapper": 995},
                           {"mapper": 996}, {"mapper": 997}, {"mapper": 998},
                           {"mapper": 999}, {"mapper": 268, "submapper": 12}):
                selection["parameters"].update(params)
                job["output"] += ".blocked"
                events = self.run_cli(268, [job], env)
                self.assertEqual(events[-1]["event"], "error", events)
                self.assertFalse(os.path.exists(log))

    def test_smd133_invalid_profile_rejected_before_writes(self):
        for i, patch in enumerate(({"submapper": 12}, {"prg_kib": 256},
                                   {"chr_kib": 8}, {"battery": True})):
            selection = self.v3_override(512, 0)
            selection["parameters"].update(mapper=268)
            selection["parameters"].update(patch)
            output = os.path.join(self.temp.name, "bad-smd-%d.nes" % i)
            log = os.path.join(self.temp.name, "bad-smd-%d.log" % i)
            events = self.run_cli(268, [{"command": "read_rom", "core": "nes",
                "request_id": "bad-smd", "output": output, "selection": selection}],
                {"RETRODE_MOCK_NES_WRITELOG": log})
            self.assertEqual(events[-1]["event"], "error", events)
            self.assertFalse(os.path.exists(output))
            self.assertFalse(os.path.exists(log))

    def test_constant_last_window_is_not_a_fingerprint_match(self):
        log = os.path.join(self.temp.name, "constant-window-writes")
        events = self.run_cli(4, [{"command": "probe", "core": "nes",
                                   "request_id": "constant-window"}],
                              {"RETRODE_MOCK_NES_CONSTANT_LAST": "1",
                               "RETRODE_MOCK_NES_WRITELOG": log})
        probe = events[-1]
        self.assertEqual(probe["event"], "probe_result", events)
        self.assertEqual(probe["probe_fingerprints"]["cpu_e000_crc32"],
                         "B2AA7578")
        false_titles = {"Break Time - The National Pool Tour (USA)",
                        "Goal! (USA)", "3-D WorldRunner (USA)", "Tetris 2 (USA)"}
        self.assertFalse(false_titles.intersection(
            c["title"] for c in probe["candidates"]))
        self.assertFalse(os.path.exists(log))

    def test_probe_does_not_write_any_registers(self):
        for mapper in (2, 3, 4, 7):
            log = os.path.join(self.temp.name, "probe-%s.log" % mapper)
            events = self.run_cli(mapper, [
                {"command": "probe", "core": "nes", "request_id": "probe"}],
                {"RETRODE_MOCK_NES_WRITELOG": log})
            self.assertEqual(events[-1]["event"], "probe_result", events)
            self.assertFalse(os.path.exists(log))

    def test_mmc1_pinned_db_probe_and_selected_dr_mario_layout(self):
        # The mock's 512-byte PRG prefix has CRC32 6607DBDA, matching
        # the pinned Sanni metadata for Dr. Mario (Europe) MMC1 submapper 5.
        # No copyrighted PRG/CHR bytes are shipped in the fixture.
        base = {"RETRODE_MOCK_NES_PRG_KIB": "32",
                "RETRODE_MOCK_NES_CHR_KIB": "32",
                "RETRODE_MOCK_NES_DRMARIO_PROBE": "1"}
        log = os.path.join(self.temp.name, "drmario-probe-writes")
        probe = {"command": "probe", "core": "nes", "request_id": "probe"}
        events = self.run_cli(1, [probe],
                              dict(base, RETRODE_MOCK_NES_WRITELOG=log))
        self.assertEqual(events[-1]["event"], "probe_result", events)
        candidates = events[-1]["candidates"]
        drmario = [c for c in candidates if c["title"] == "Dr. Mario (Europe)"]
        self.assertEqual(len(drmario), 1, events)
        self.assertEqual(drmario[0]["mapper"], 1)
        self.assertEqual(drmario[0]["submapper"], 5)
        self.assertEqual(drmario[0]["prg_kib"], 32)
        self.assertEqual(drmario[0]["chr_kib"], 32)
        self.assertTrue(drmario[0]["read_supported"])
        self.assertEqual(events[-1]["mapping"], "mmc1")
        self.assertFalse(os.path.exists(log))

        events = self.run_cli(1, [probe], base)
        drmario = [c for c in events[-1]["candidates"]
                  if c["title"] == "Dr. Mario (Europe)"]
        self.assertEqual(len(drmario), 1)
        self.assertTrue(drmario[0]["read_supported"])
        job = {"command": "read_rom", "core": "nes",
               "request_id": "drmario-db", "layout_id": "m1s5-32-32",
               "output": os.path.join(self.temp.name, "drmario-db.nes")}
        events = self.run_cli(1, [job], base)
        self.assertEqual(events[-1]["event"], "result", events)
        self.assertFalse(events[-1]["verified"])
        self.assertEqual(events[-1]["layout_id"], "m1s5-32-32")
        with io.open(job["output"], "rb") as handle:
            data = handle.read()
        self.assertEqual(len(data), 16 + 64 * 1024)
        self.assertEqual(data[:3], b"NES")
        self.assertEqual(data[4:7], bytes(bytearray([2, 4, 0x10])))
        self.assertEqual(data[3], 0x1a)
        self.assertEqual(data[8], 0x50)  # pinned NES2 submapper 5 header

    def test_mmc1_manual_submapper5_unknown_uses_nes2_header(self):
        job = self.cmd(1, 32, 32, "mmc1-s5-unknown")
        job["submapper"] = 5
        events = self.run_cli(1, [job], {
            "RETRODE3_MMC1_TEST_ACK": "NO_BATTERY_TEST_ONLY",
            "RETRODE_MOCK_NES_PRG_KIB": "32",
            "RETRODE_MOCK_NES_CHR_KIB": "32"})
        self.assertEqual(events[-1]["event"], "result", events)
        self.assertFalse(events[-1]["verified"])
        self.assertEqual(events[-1]["layout_id"], "m1s5-32-32")
        with io.open(job["output"], "rb") as handle:
            data = handle.read()
        self.assertEqual(data[7] & 0x0c, 0x08)
        self.assertEqual(data[8] >> 4, 5)
        self.assertEqual(data[4], 2)
        self.assertEqual(data[5], 4)

    def test_mmc1_pinned_full_payload_crc_verifies_unique_title(self):
        # Synthetic 32/32 ROM: only 4 CHR bytes patched to the real
        # reference CRC. No original Nintendo ROM bytes are embedded.
        job = {"command": "read_rom", "core": "nes",
               "request_id": "drmario-verified", "layout_id": "m1s5-32-32",
               "output": os.path.join(self.temp.name, "drmario-verified.nes")}
        events = self.run_cli(1, [job], {
            "RETRODE3_MMC1_TEST_ACK": "NO_BATTERY_TEST_ONLY",
            "RETRODE_MOCK_NES_PRG_KIB": "32",
            "RETRODE_MOCK_NES_CHR_KIB": "32",
            "RETRODE_MOCK_NES_DRMARIO_PROBE": "1",
            "RETRODE_MOCK_NES_DRMARIO_CRC": "1"})
        result = events[-1]
        self.assertEqual(result["event"], "result", events)
        self.assertTrue(result["verified"], events)
        self.assertEqual(result["title"], "Dr. Mario (Europe)")
        self.assertEqual(result["payload_crc32"], "9735D267")
        self.assertTrue(result["matched_candidate_id"].startswith("mmc1-"))
        with io.open(job["output"], "rb") as handle:
            data = handle.read()
        self.assertEqual(data[8], 0x50)  # database submapper 5
        self.assertEqual(zlib.crc32(data[16:]) & 0xffffffff, 0x9735D267)

    def test_mmc1_chr_rom_and_prg_size_matrix(self):
        # Physical regression cases: 32K/32K and 128K/32K cartridges.
        # No separate laboratory build or environment acknowledgement.
        for p, c in ((32, 32), (128, 32), (128, 0),
                     (256, 64), (512, 0)):
            name = "mmc1-%d-%d" % (p, c)
            job = self.cmd(1, p, c, name)
            log = os.path.join(self.temp.name, name + "-writes")
            extra = {"RETRODE_MOCK_NES_PRG_KIB": str(p),
                     "RETRODE_MOCK_NES_CHR_KIB": str(c),
                     "RETRODE_MOCK_NES_WRITELOG": log}
            events = self.run_cli(1, [job], extra)
            result = events[-1]
            self.assertEqual(result["event"], "result", (name, events))
            self.assertEqual(result["layout_id"], "m1-%d-%d" % (p, c))
            self.assertFalse(result["verified"])
            with io.open(job["output"], "rb") as handle:
                data = handle.read()
            self.assertEqual(data, fixture_rom(1, p, c))
            self.assertEqual(result["bytes_written"], len(data))
            self.assertEqual(result["payload_crc32"],
                             "%08X" % (zlib.crc32(data[16:]) & 0xffffffff))
            with io.open(log, "r", encoding="utf-8") as handle:
                writes = [tuple(int(x) for x in line.split())
                          for line in handle if line.strip()]
            # Check every serial bit and register, not just write count.
            # The pinned generator patches select a single outer 256 KiB
            # bank per PRG bank, and explicitly restore 8 KiB CHR mode.
            def serial(addr, value):
                return [(addr, (value >> bit) & 1, 10) for bit in range(5)]
            expected = []
            if p == 32:
                expected.append((0x8000, 0x80, 10))
            else:
                for bank in range(p // 16):
                    expected.append((0x8000, 0x80, 10))
                    expected.extend(serial(0x8000, 0x0c))
                    if p == 512:
                        expected.extend(serial(0xa000, 0x10 if bank >= 16 else 0))
                    expected.extend(serial(0xe000, bank))
            for bank in range(0, c // 4, 2):
                expected.append((0x8000, 0x80, 10))
                expected.extend(serial(0x8000, 0x0c))
                expected.extend(serial(0xa000, bank))
            self.assertEqual(writes, expected, name)

    def test_mmc1_chr_rom_is_available_without_lab_ack(self):
        job = self.cmd(1, 32, 32, "mmc1-normal")
        writes = os.path.join(self.temp.name, "mmc1-normal-writes")
        events = self.run_cli(1, [job], {
            "RETRODE_MOCK_NES_PRG_KIB": "32",
            "RETRODE_MOCK_NES_CHR_KIB": "32",
            "RETRODE_MOCK_NES_WRITELOG": writes})
        self.assertEqual(events[-1]["event"], "result", events)
        self.assertEqual(events[-1]["layout_id"], "m1-32-32")
        self.assertTrue(os.path.isfile(job["output"]))
        self.assertTrue(os.path.isfile(writes))

    def test_mmc1_manual_override_cannot_bypass_known_battery_fingerprint(self):
        # Synthetic first-window CRC A24E2D45 is the pinned MMC1 entry
        # for A Ressha de Ikou, which has battery-backed PRG-RAM.
        # Deliberately lie with battery=0: no register writes are allowed.
        job = self.cmd(1, 128, 16, "mmc1-known-battery")
        write_log = os.path.join(self.temp.name, "mmc1-known-battery-writes")
        probe = {"command": "probe", "core": "nes", "request_id": "battery-probe"}
        env = {"RETRODE_MOCK_NES_PRG_KIB": "128",
               "RETRODE_MOCK_NES_CHR_KIB": "16",
               "RETRODE_MOCK_NES_BATTERY_PROBE": "1",
               "RETRODE_MOCK_NES_WRITELOG": write_log}
        events = self.run_cli(1, [probe], env)
        self.assertEqual(events[-1]["event"], "probe_result", events)
        match = [c for c in events[-1]["candidates"]
                 if c["title"] == "A Ressha de Ikou (Japan)"]
        self.assertEqual(len(match), 1, events)
        self.assertFalse(match[0]["read_supported"])
        events = self.run_cli(1, [job], env)
        self.assertEqual(events[-1]["event"], "error", events)
        self.assertIn("battery-backed fingerprint", events[-1]["message"])
        self.assertFalse(os.path.exists(job["output"]))
        self.assertFalse(os.path.exists(write_log))

    def test_mmc1_battery_layout_remains_rejected(self):
        job = self.cmd(1, 128, 0, "mmc1-battery")
        job["battery"] = 1
        log = os.path.join(self.temp.name, "mmc1-battery-writes")
        events = self.run_cli(1, [job], {"RETRODE_MOCK_NES_WRITELOG": log})
        self.assertEqual(events[-1]["event"], "error", events)
        self.assertFalse(os.path.exists(job["output"]))
        self.assertFalse(os.path.exists(log))

    def test_mmc1_sgrom_bank_dump_crc_and_serial_order(self):
        job = self.cmd(1, 128, 0, "mmc1-sgrom")
        log = os.path.join(self.temp.name, "mmc1-sgrom-writes")
        events = self.run_cli(1, [job], {
            "RETRODE3_MMC1_NO_PRG_RAM_ACK":
                "RAD_RACER_SGROM_128K_CHRRAM_NO_WRAM",
            "RETRODE_MOCK_NES_WRITELOG": log})
        result = events[-1]
        self.assertEqual(result["event"], "result", events)
        self.assertFalse(result["verified"])
        self.assertEqual(result["layout_id"], "m1-128-0")
        with io.open(job["output"], "rb") as handle:
            data = handle.read()
        self.assertEqual(data, fixture_rom(1, 128, 0))
        self.assertEqual(result["crc32"],
                         "%08X" % (zlib.crc32(data) & 0xffffffff))
        self.assertEqual(result["payload_crc32"],
                         "%08X" % (zlib.crc32(data[16:]) & 0xffffffff))
        with io.open(log, "r", encoding="utf-8") as handle:
            writes = [tuple(int(v) for v in row.split())
                      for row in handle if row.strip()]
        self.assertEqual(len(writes), 8 * 11)
        for bank in range(8):
            seq = writes[bank * 11:(bank + 1) * 11]
            self.assertEqual(seq[0], (0x8000, 0x80, 10))
            self.assertEqual(seq[1:6],
                [(0x8000, (0x0c >> i) & 1, 10) for i in range(5)])
            self.assertEqual(seq[6:],
                [(0xe000, (bank >> i) & 1, 10) for i in range(5)])
        self.assertFalse(any(addr < 0x8000 for addr, value, mode in writes))

    def test_mmc1_sgrom_failed_write_does_not_publish(self):
        job = self.cmd(1, 128, 0, "mmc1-fault")
        events = self.run_cli(1, [job], {
            "RETRODE3_MMC1_NO_PRG_RAM_ACK":
                "RAD_RACER_SGROM_128K_CHRRAM_NO_WRAM",
            "RETRODE_MOCK_NES_WRITE_FAIL": "1"})
        self.assertEqual(events[-1]["event"], "error", events)
        self.assertFalse(os.path.exists(job["output"]))

    def test_mmc1_unsupported_submapper_remains_closed(self):
        job = self.cmd(1, 128, 64, "mmc1-invalid-submapper")
        job["submapper"] = 7
        log = os.path.join(self.temp.name, "mmc1-invalid-writes")
        events = self.run_cli(1, [job],
                              {"RETRODE_MOCK_NES_WRITELOG": log})
        self.assertEqual(events[-1]["event"], "error", events)
        self.assertFalse(os.path.exists(job["output"]))
        self.assertFalse(os.path.exists(log))

    def test_bus_conflicts_without_safe_address_fail_before_writes(self):
        for mapper, p, c in ((2, 64, 0), (3, 32, 32), (7, 128, 0)):
            job = self.cmd(mapper, p, c, "no-safe-%s" % mapper)
            log = os.path.join(self.temp.name, "no-safe-writes-%s" % mapper)
            attempts = log + ".attempts"
            events = self.run_cli(mapper, [job],
                         {"RETRODE_MOCK_NES_NO_CONFLICT_SAFE": "1",
                          "RETRODE_MOCK_NES_WRITELOG": log,
                          "RETRODE_MOCK_NES_WRITE_ATTEMPTS": attempts})
            self.assertEqual(events[-1]["event"], "error", events)
            self.assertIn("bus-conflict-safe", events[-1]["message"])
            self.assertFalse(os.path.exists(job["output"]))
            self.assertFalse(os.path.exists(log))
            self.assertFalse(os.path.exists(attempts))

    def test_bus_conflict_missing_later_bank_aborts_without_fallback(self):
        shutil.copyfile(PRODUCTION_MODULE, os.path.join(self.available, "nes.so"))
        for mapper, p, c, expected_values in (
                (94, 128, 0, [0]), (66, 128, 32, [0, 16, 32, 48, 0])):
            name = "late-conflict-%d" % mapper
            selection = self.v3_override(p, c)
            selection["parameters"]["mapper"] = mapper
            output = os.path.join(self.temp.name, name + ".nes")
            attempts = output + ".attempts"
            log = output + ".writes"
            job = {"command": "read_rom", "core": "nes", "request_id": name,
                   "output": output, "selection": selection}
            events = self.run_cli(mapper, [job], {
                "RETRODE_MOCK_NES_PRG_KIB": str(p),
                "RETRODE_MOCK_NES_CHR_KIB": str(c),
                "RETRODE_MOCK_NES_LATE_CONFLICT_MISS": "1",
                "RETRODE_MOCK_NES_WRITE_ATTEMPTS": attempts,
                "RETRODE_MOCK_NES_WRITELOG": log})
            self.assertEqual(events[-1]["event"], "error", (mapper, events))
            self.assertIn("bus-conflict-safe", events[-1]["message"])
            self.assertFalse(os.path.exists(output))
            with io.open(attempts, encoding="utf-8") as handle:
                writes = [tuple(int(v) for v in line.split()) for line in handle]
            self.assertEqual([v for a, v, mode in writes], expected_values)
            self.assertTrue(all(mode == 10 and a >= (0xc000 if mapper == 94 else 0x8000)
                                for a, v, mode in writes))
            with io.open(log, encoding="utf-8") as handle:
                self.assertEqual(writes, [tuple(int(v) for v in line.split()) for line in handle])

    def test_new_mapper_battery_layouts_rejected_before_write(self):
        shutil.copyfile(PRODUCTION_MODULE, os.path.join(self.available, "nes.so"))
        for mapper, p, c in ((2, 64, 0), (3, 32, 32),
                             (4, 128, 64), (7, 128, 0)):
            for v3 in (False, True):
                name = "battery-%s-%s" % (mapper, v3)
                log = os.path.join(self.temp.name, name + ".log")
                job = self.cmd(mapper, p, c, name)
                job["battery"] = 1
                if v3:
                    for key in ("mapper", "submapper", "prg_kib", "chr_kib",
                                "mirroring", "battery"):
                        del job[key]
                    job["selection"] = self.v3_override(p, c)
                    job["selection"]["parameters"].update(mapper=mapper, battery=True)
                events = self.run_cli(mapper, [job], {"RETRODE_MOCK_NES_WRITELOG": log})
                self.assertEqual(events[-1]["event"], "error", events)
                self.assertFalse(os.path.exists(job["output"]))
                self.assertFalse(os.path.exists(log))

    def test_failed_bank_write_does_not_publish_partial(self):
        job = self.cmd(4, 128, 64, "write-fail")
        events = self.run_cli(4, [job],
                              {"RETRODE_MOCK_NES_WRITE_FAIL": "1"})
        self.assertEqual(events[-1]["event"], "error", events)
        self.assertFalse(os.path.exists(job["output"]))
        self.assertFalse(any(name.startswith("write-fail.nes.partial-")
                             for name in os.listdir(self.temp.name)))

    def test_unsafe_mapper_sizes_and_submappers_rejected(self):
        for m, p, c, sub in ((2, 32, 0, 0), (3, 128, 32, 0),
                             (4, 64, 300, 0), (7, 128, 8, 0),
                             (2, 64, 0, 3)):
            job = self.cmd(m, p, c, "invalid-%s-%s" % (m, sub))
            job["submapper"] = sub
            events = self.run_cli(m, [job])
            self.assertEqual(events[-1]["event"], "error", events)
            self.assertFalse(os.path.exists(job["output"]))


if __name__ == "__main__":
    unittest.main()
