"""Exercise optical profiles through the compiled owner, including maintenance refusal."""
import subprocess
import unittest

from fixture_transcript import FIXTURE, invoke, records


def terminal(run):
    return [row for row in records(run.stdout) if row["state"] == "terminal"]


class FiberTranscript(unittest.TestCase):
    def test_each_strapped_grade_interface_and_duplex(self):
        for variant in ("DP83822IF", "DP83822HF"):
            for wire in (("--mii",), ("--rmii-role", "leader"), ("--rmii-role", "follower")):
                for duplex, bmcr in (("half", "2000"), ("full", "2100")):
                    with self.subTest(variant=variant, wire=wire, duplex=duplex):
                        opts = ("--variant", variant, "--fiber", *wire, "--sd-wired", "--sd-strap",
                                "--fx-latch-low", "--trace-writes")
                        commands = (f"session fx\ncaps\nfiber straps\nfiber medium\n"
                                    f"configuration apply fx {duplex} low 7 13\nrecovery reset hard\n"
                                    "configuration verify\nconfiguration observed\n"
                                    "link read 12\nfiber refresh 1000\nfiber sample\n").encode()
                        run = invoke(commands, *opts)
                        rows = terminal(run)
                        self.assertEqual([r["primary"] for r in rows], ["OK"] * 11)
                        self.assertEqual((rows[0]["medium"], rows[0]["boot_medium"], rows[0]["sd_wired"]),
                                         ("fiber", "fiber", "1"))
                        self.assertEqual((rows[1]["modes"], rows[1]["fiber_modes"], rows[1]["copper_modes"]),
                                         ("12", "12", "15"))
                        self.assertEqual((rows[2]["boot_fx"], rows[2]["sd_strap"]), ("1", "1"))
                        self.assertEqual(int(rows[3]["cr2"]), 0x4082)
                        self.assertEqual(rows[5]["persistent_restored"], "1")
                        self.assertEqual((rows[7]["trust"], rows[7]["duplex"], rows[7]["drive_code"]),
                                         ("VERIFIED", duplex, "13"))
                        self.assertEqual((rows[8]["observation"], rows[8]["partner_valid"]), ("untracked", "0"))
                        self.assertEqual((rows[-1]["sample_token"], rows[-1]["first"], rows[-1]["second"],
                                          rows[-1]["observed_up"], rows[-1]["force"]), (rows[-2]["op"], "0", "4", "1", "1"))
                        trace = run.stderr.decode().splitlines()
                        for expected in ("0465 0049", "0040 a16f", "0403 9dcf", f"0000 {bmcr}"):
                            self.assertGreaterEqual(trace.count("mdio-write 1f " + expected), 2)
                        self.assertEqual(trace.count("mdio-write 1f 001f 4000"), 1)
                        self.assertFalse(any(line.split()[2] in ("0004", "0009", "000b", "0019", "030e") for line in trace))

    def test_declared_medium_is_independent_of_software_and_samples(self):
        for simulated in ("--strap-medium", "--live-medium"):
            rows = terminal(invoke(b"session mismatch\ncached health\nconnection initialize none\ncached link\n",
                                   "--variant", "DP83822IF", "--mii", "--fiber", simulated, "copper"))
            self.assertEqual((rows[0]["medium"], rows[1]["initialized"], rows[2]["primary"]),
                             ("fiber", "0", "CONFIG_MISMATCH"))
            self.assertEqual((rows[3]["valid"], rows[3]["stale"], rows[3]["change_tracked"]), ("0", "1", "0"))
        for sd in ((), ("--sd-strap",), ("--sd-wired",)):
            rows = terminal(invoke(b"session sd\nfiber straps\nconfiguration apply fx half low 0 15\n",
                                   "--variant", "DP83822HF", "--mii", "--fiber", *sd))
            self.assertEqual(rows[0]["sd_wired"], str(int("--sd-wired" in sd)))
            self.assertEqual(rows[1]["sd_strap"], str(int("--sd-strap" in sd)))
            self.assertNotEqual(rows[2]["primary"], "OK")
        for variant, interface in (("DP83822I", "--mii"), ("DP83822H", "--mii"), ("DP83822IF", "--rgmii")):
            run = subprocess.run((FIXTURE, "--variant", variant, interface, "--fiber"), input=b"", capture_output=True, timeout=5)
            self.assertEqual(run.returncode, 2)
            self.assertFalse(records(run.stdout))

    def test_preflight_and_maintenance_refusal(self):
        run = invoke(b"cached transport\nconfiguration validate an 12 none auto 0\n"
                     b"configuration validate forced 10 full auto 0\nconfiguration validate forced 100 half mdi 1\n"
                     b"configuration validate fx half low 8 13\nconfiguration validate fx half low 2 16\n"
                     b"fiber refresh 1000\nfiber sample\ncached transport\n",
                     "--variant", "DP83822IF", "--fiber", "--mii", "--deny-maintenance", "--trace-writes")
        rows = terminal(run)
        self.assertTrue(all(r["primary"] != "OK" and r["op"] == "0" for r in rows[1:7]))
        self.assertEqual((rows[6]["primary"], rows[7]["sample_token"]), ("BUSY", "0"))
        for k in ("attempted", "completed", "batches"):
            self.assertEqual(rows[0][k], rows[-1][k])
        self.assertNotIn(b"001f 4000", run.stderr)


if __name__ == "__main__":
    unittest.main()
