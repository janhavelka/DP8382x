"""Run every campaign through the compiled producer and attack each evidence field."""

import contextlib
from copy import deepcopy
import hashlib
import io
import json
from pathlib import Path
import subprocess
import sys
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch

from test_hil_runner import NONCE, REVISION, runner, use_suite_provenance
from test_hil_serial import Port, arguments as serial_arguments, device_identity, invoke
from dp8382x_hil_artifacts import EvidenceError, aggregate
from dp8382x_hil_campaign import CASES, Profile
from dp8382x_hil_protocol import Decoder, PREFIX, ProtocolError


ROOT = Path(__file__).resolve().parents[1]
FIXTURE = None
WORK = ROOT / "build" / "hil-campaign-tests"


def decoded(raw):
    decoder = Decoder()
    rows = decoder.feed(raw)
    decoder.finish()
    return rows


def row_lines(raw):
    return [line for line in raw.splitlines(keepends=True) if line.startswith(PREFIX)]


def replay(receipt, records):
    """Run the same state transitions used for replay of complete run manifests."""
    evidence = receipt["campaign"]
    session = runner.CampaignSession(NONCE, receipt["expectations"], evidence["declaration"], evidence["interventions"])
    try:
        for record in records:
            session.accept(record)
        session.finish()
    except ProtocolError:
        return "INCONCLUSIVE"
    return aggregate({**receipt, **session.evidence()})


def assert_required_fields(test, name, data, raw, replay_fn=replay, include_setup=False):
    """Mutate every required field, including setup when the replay consumes it."""
    lines = row_lines(raw)
    original = decoded(raw)
    test.assertEqual(len(lines), len(original))
    nonce = data["commands"][0].split(" ", 1)[1]
    start = next(i for i, row in enumerate(original) if row.fields.get("nonce") == nonce)
    mutations = 0
    for index in range(0 if include_setup else start, len(lines)):
        fields = lines[index][len(PREFIX):-2].split(b" ")
        for field_index, field in enumerate(fields):
            key = field.split(b"=", 1)[0]
            before, after = fields[:field_index], fields[field_index + 1:]
            for altered in (before + after, before + [key + b"=__bad__"] + after,
                            before + [field, field] + after):
                mutations += 1
                try:
                    row, = decoded(PREFIX + b" ".join(altered) + b"\r\n")
                except ProtocolError:
                    continue
                if replay_fn(data, [*original[:index], row, *original[index + 1:]]) == "PASS":
                    test.fail(f"{name} accepted altered {key!r} at record {index}: {altered!r}")
    return mutations


class PlanTests(unittest.TestCase):
    def test_p22_saved_profiles_can_be_restored_through_the_cli(self):
        for mode, speed, flags, allowed in (
                ("an", 0, 128 + 512 + 2048, True), ("forced", 100, 64 + 2048, True),
                ("forced", 10, 64 + 2048, False), ("forced", 100, 32, False),
                ("an", 0, 128, False), ("an", 0, 2048, False), ("an", 0, 256, False),
                ("an", 0, 128 + 768 + 2048, False), ("an", 0, 24, False)):
            profile = Profile(mode, 8 if mode == "an" else 0, speed,
                              "unknown" if mode == "an" else "full", flags=flags)
            self.assertEqual(profile.replayable(robust_optional=True, p22=True), allowed, profile)

    def test_guide_lists_the_exact_cases(self):
        guide = (ROOT / "docs" / "hardware-validation.md").read_text(encoding="utf-8")
        original = guide.split("## Feature fixtures", 1)[0]
        names = [line.split("`")[1] for line in original.splitlines() if line.startswith("| `")]
        self.assertEqual(set(names), CASES.keys())
        self.assertEqual(len(names), len(CASES))
        self.assertEqual({case.group for case in CASES.values()}, {"observation", "configuration", "modes", "faults"})

    def test_zero_case_and_skip_only_cannot_pass(self):
        base = {"identity": {"boot": 1}, "runner": {"revision": "unknown"}, "complete": True, "issues": [],
                "commands": ["session example"], "expectations": dict.fromkeys(runner.TARGET_FIELDS)}
        for cases in ([], [{"id": "int-pin", "verdict": "BLOCKED", "executed": False, "primary": None,
                            "restoration": {"required": False, "verdict": "NOT RUN"}}]):
            self.assertEqual(aggregate({**base, "cases": cases}), "INCONCLUSIVE")

    def test_operator_acknowledgment_is_specific_to_the_current_prompt(self):
        for response, verdict in (("replug 0123456789ab", "acknowledged"),
                                  ("replug abcdef012345", "declined"), ("replug", "declined")):
            with self.subTest(response=response), contextlib.ExitStack() as stack:
                stdin = SimpleNamespace(isatty=lambda: True, fileno=lambda: 7)
                stack.enter_context(patch.object(runner.sys, "stdin", stdin))
                stack.enter_context(patch.object(runner.secrets, "token_hex", return_value="0123456789ab"))
                stack.enter_context(contextlib.redirect_stderr(io.StringIO()))
                if runner.os.name == "nt":
                    import msvcrt
                    stack.enter_context(patch.object(msvcrt, "kbhit", return_value=True))
                    stack.enter_context(patch.object(msvcrt, "getwch", side_effect=response + "\r"))
                else:
                    import select
                    stack.enter_context(patch.object(select, "select", return_value=([stdin], [], [])))
                    stack.enter_context(patch.object(runner.os, "read",
                                                     side_effect=[c.encode("ascii") for c in response + "\n"]))
                self.assertEqual(runner.operator_acknowledgment("replug", runner.time.monotonic() + 1), verdict)

    def test_operator_read_failure_supplies_a_recoverable_receipt(self):
        receipts = []
        campaign = SimpleNamespace(declaration={"intervention_timeout_ms": 1_000}, last=SimpleNamespace(req=3, boot=2))
        session = SimpleNamespace(campaign=campaign, intervene=receipts.append)

        def disconnected(_action, _deadline):
            raise OSError("simulated console input failure")

        runner.intervention(session, runner.Intervention("unplug", False), "operator",
                            runner.time.monotonic() + 1, disconnected)
        self.assertEqual(len(receipts), 1)
        self.assertEqual((receipts[0]["outcome"], receipts[0]["after_req"], receipts[0]["boot"]), ("failed", 3, 2))

    def test_campaign_mutation_option_cannot_select_the_passive_suite(self):
        args = ["dry-run", "--suite", "passive", "--target", "host", "--backend", "sim-mdio",
                "--variant", "DP83826I", "--interface", "RMII", "--address", "1", "--reinitialize"]
        with contextlib.redirect_stderr(io.StringIO()) as stderr:
            self.assertEqual(runner.main(args), 2)
        self.assertIn("campaign options require --suite campaign", stderr.getvalue())


@unittest.skipUnless(FIXTURE or "--fixture" in sys.argv, "run with the compiled CLI fixture")
class CompiledCampaignTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        use_suite_provenance(cls)
        WORK.mkdir(parents=True, exist_ok=True)
        directory = tempfile.TemporaryDirectory(dir=WORK)
        cls.addClassCleanup(directory.cleanup)
        cls.folder = Path(directory.name)
        cls.positives = {}
        for case in CASES.values():
            if case.id == "int-pin":
                continue
            result, data, raw = cls.run_case(case.id)
            if result or data["verdict"] != "PASS":
                raise AssertionError((case.id, result, data["issues"], data["cases"]))
            cls.positives[case.id] = (data, raw)

    @classmethod
    def run_case(cls, name, suffix="", extra=(), peer=None):
        run = name + suffix
        args = ["run-fixture", str(FIXTURE), "--suite", "campaign", "--case", name,
                "--target", "host", "--backend", "sim-mdio", "--variant", "DP83826I", "--interface", "RMII",
                "--address", "1", "--firmware", REVISION, "--fixture-identity", REVISION, "--clock", "simulated",
                "--console", "host-stdio", "--baud", "0", "--operating-mode", "enhanced", "--polling", "exclusive",
                "--board", "compiled-P50", "--authorization", "offline-qualification", "--nonce", NONCE,
                "--out-dir", str(cls.folder), "--run", run]
        spec = CASES[name]
        if name == "fiber-refresh":
            args += ["--variant", "DP83822IF", "--fixture-variant", "DP83822IF", "--operating-mode", "none",
                     "--medium", "fiber", "--fixture-medium", "fiber", "--rmii-role", "leader",
                     "--fixture-rmii-role", "leader"]
        elif "fiber" not in extra:
            args += ["--port-mirror", "mirrored"]
        if spec.peer:
            args += ["--peer", "simulated-peer", "--cable", "simulated-cable", "--peer-profile",
                     spec.peer if peer is None else peer]
        if name == "cold-boot":
            args += ["--power-record", "simulated-power-sequence", "--previous-boot", "0"]
        with contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()):
            result = runner.main(args + list(extra))
        path = cls.folder / (run + ".json")
        return result, json.loads(path.read_text(encoding="utf-8")), path.with_suffix(".txt").read_bytes()

    def test_complete_real_transcripts_and_restore(self):
        for name, (data, raw) in self.positives.items():
            with self.subTest(case=name):
                self.assertEqual(runner.verify(self.folder / (name + ".json")), data)
                self.assertEqual(replay(data, decoded(raw)), "PASS")
                if CASES[name].target:
                    self.assertIn("configuration apply an 15 asymmetric mdix 3", data["commands"])
                    self.assertEqual(data["cases"][0]["restoration"]["verdict"], "PASS")
                self.assertFalse(any(text.startswith("$") for text in data["commands"]))
        delayed, _ = self.positives["bounded-recovery"]
        self.assertGreater(delayed["commands"].count("link read 8"), 3)
        result, data, _ = self.run_case("observe", "-basic", ("--operating-mode", "basic", "--interface", "MII"))
        self.assertEqual((result, data["verdict"]), (0, "PASS"))

    def test_normal_routes_never_inherit_the_mirrored_case_or_entry(self):
        for case, command in (("owned-apply", "configuration apply an 9 symmetric auto 0"),
                              ("forced-100-half", "configuration apply forced 100 half auto 1")):
            code, data, raw = self.run_case(case, "-normal", ("--port-mirror", "normal"))
            self.assertEqual((code, replay(data, decoded(raw))), (0, "PASS"), data["cases"])
            self.assertIn(command, data["commands"])
            self.assertIn("configuration apply an 15 asymmetric mdix 1", data["commands"])
            self.assertEqual(CASES[case].target.apply(), command)
            mirrored = self.positives[case][0]["commands"]
            self.assertIn(command[:-1] + str(int(command[-1]) | 2), mirrored)
            self.assertIn("configuration apply an 15 asymmetric mdix 3", mirrored)

    def test_fresh_mirror_after_each_reset_and_mask_only(self):
        for case in ("hard", "pcs", "restart"):
            for route, bits in (("normal", 0), ("mirrored", 0x0060)):
                with self.subTest(case=case, route=route):
                    if bits:
                        data, raw = self.positives[case]
                    else:
                        code, data, raw = self.run_case(case, "-normal", ("--port-mirror", route))
                        self.assertEqual(code, 0, data["cases"])
                    commands = data["commands"]
                    reset = next(cmd for cmd in commands if cmd.startswith("recovery "))
                    self.assertEqual(commands[commands.index(reset) + 1], "link read 15")
                    for flip in (0x20, 0x40, 0x60, 0xFF9F):
                        rows = decoded(raw)
                        link = next(row for row in rows if row.cmd == "link.read")
                        self.assertEqual(int(link.fields["cr3"]) & 0x60, bits)
                        link.fields["cr3"] = str(int(link.fields["cr3"]) ^ flip)
                        self.assertEqual(replay(data, rows) == "PASS", flip == 0xFF9F)

    def test_mirror_loss_without_cleanup_debt_preserves_the_original_failure(self):
        send = runner.FixtureProcess.send

        def lose(fixture, line, deadline=None):
            if line == b"link read 15\n":
                send(fixture, b"$lose-mirror\n", deadline)
            return send(fixture, line, deadline)

        with patch.object(runner.FixtureProcess, "send", lose):
            for case in ("hard", "pcs", "restart"):
                for allowed in (False, True):
                    suffix = f"-loss-{allowed}"
                    with self.subTest(case=case, allowed=allowed):
                        code, data, raw = self.run_case(case, suffix, ("--reinitialize",) if allowed else ())
                        row, = data["cases"]
                        self.assertEqual((code, row["verdict"]), (1, "FAIL"), row)
                        self.assertEqual(row["primary"], {"code": "INVALID_CONFIG", "detail": 9})
                        self.assertEqual(row["restoration"]["verdict"], "PASS" if allowed else "NOT RUN", row)
                        self.assertEqual(runner.verify(self.folder / (case + suffix + ".json")), data)
                        rows = decoded(raw)
                        loss = next(i for i, record in enumerate(rows) if record.cmd == "link.read")
                        self.assertEqual(next(r.fields["cleanup_owed"] for r in rows[loss:]
                                              if r.cmd == "cached.operation"), "0")
                        self.assertEqual(next(r.fields["initialized"] for r in rows[loss:]
                                              if r.cmd == "cached.health"), "0")
                        cleanup = data["commands"][data["commands"].index("link read 15") + 1:]
                        if allowed:
                            start = cleanup.index("connection initialize none")
                            self.assertEqual(cleanup[start:start + 5], [
                                "connection initialize none", "configuration apply an 15 asymmetric mdix 3",
                                "configuration verify", "configuration desired", "configuration observed"])
                        else:
                            self.assertIn("was not restored", row["message"])
                            self.assertFalse(any(c.startswith(("connection ", "configuration apply")) for c in cleanup))

    def test_retained_verify_can_be_delivered_after_deadline(self):
        data, raw = self.positives["owned-apply"]
        rows = decoded(raw)
        admission = next(row for row in rows if row.cmd == "configuration.verify" and row.state == "admitted")
        terminal = next(row for row in rows if row.req == admission.req and row.state == "terminal")
        terminal.fields["time_us"] = str(int(admission.fields["deadline_us"]) + 1)
        campaign = data["campaign"]
        session = runner.CampaignSession(NONCE, data["expectations"], campaign["declaration"], campaign["interventions"])
        for row in rows[:rows.index(terminal) + 1]:
            session.accept(row)
        self.assertEqual(session.results[-1].terminal, terminal)
        self.assertEqual(session.campaign.last.req, terminal.req)

    def test_every_field_occurrence_is_required(self):
        mutations = sum(assert_required_fields(self, name, data, raw)
                        for name, (data, raw) in self.positives.items())
        self.assertGreater(mutations, 30_000)

    def test_grade_mode_and_artifact_identity(self):
        for variant, other, basic, enhanced in (
                ("DP83826E", "DP83826I", 0xA111, 0xA131),
                ("DP83826AI", "DP83826AE", 0xA114, 0xA134),
                ("DP83826AE", "DP83826AI", 0xA114, 0xA134)):
            for mode, id2 in (("basic", basic), ("enhanced", enhanced)):
                with self.subTest(variant=variant, mode=mode):
                    run = f"-{variant}-{mode}"
                    args = ("--fixture-variant", variant, "--variant", variant, "--operating-mode", mode)
                    result, data, raw = self.run_case("observe", run, args)
                    self.assertEqual((result, data["verdict"]), (0, "PASS"), data["issues"])
                    self.assertEqual(data["identity"]["variant"], variant)
                    device = next(row for row in decoded(raw) if row.cmd == "connection.identity")
                    self.assertEqual((device.fields["id2"], device.fields["mode"]), (str(id2), mode))
                    path = self.folder / ("observe" + run + ".json")
                    self.assertEqual(runner.verify(path), data)

                    # Recompute the digest; the decoded observation must independently reject
                    # a swapped grade or a valid ID and revision from the other generation.
                    wrong_id = (id2 & 0xFFF0) | (1 if (id2 & 15) == 4 else 4)
                    for changed in (raw.replace(variant.encode(), other.encode()),
                                    raw.replace(f"id2={id2} ".encode(), f"id2={wrong_id} ".encode())
                                       .replace(f"revision={id2 & 15} ".encode(), f"revision={wrong_id & 15} ".encode())):
                        self.assertNotEqual(changed, raw)
                        path.with_suffix(".txt").write_bytes(changed)
                        forged = deepcopy(data)
                        forged["transcript"]["sha256"] = hashlib.sha256(changed).hexdigest()
                        path.write_text(json.dumps(forged), encoding="utf-8")
                        with self.assertRaises((EvidenceError, ProtocolError)):
                            runner.verify(path)

                    path.with_suffix(".txt").write_bytes(raw)
                    for field in ("identity", "expectations"):
                        forged = deepcopy(data)
                        forged[field]["variant"] = other
                        path.write_text(json.dumps(forged), encoding="utf-8")
                        with self.assertRaises((EvidenceError, ProtocolError)):
                            runner.verify(path)

            result, data, _ = self.run_case("observe", "-wrong-" + variant,
                                            ("--fixture-variant", other, "--variant", variant))
            self.assertEqual(result, 2)
            self.assertEqual(data["identity"]["variant"], other)
            self.assertIn("identity mismatch: variant", " ".join(data["issues"]))
            self.assertEqual(len(data["commands"]), 1)

    def test_p22_copper_campaign_receipts(self):
        for name, grade, interface in (("observe", "DP83822I", "RGMII"),
                                       ("hard", "DP83822H", "RMII"),
                                       ("forced-10-half", "DP83822HF", "MII"),
                                       ("an-100-full", "DP83822IF", "RMII")):
            with self.subTest(grade=grade, case=name):
                args = ("--fixture-variant", grade, "--variant", grade, "--medium", "copper",
                        "--interface", interface, "--operating-mode", "none")
                result, data, raw = self.run_case(name, "-822-" + grade, args)
                self.assertEqual((result, data["verdict"]), (0, "PASS"), (data["issues"], data["cases"]))
                self.assertEqual(replay(data, decoded(raw)), "PASS")
                self.assertEqual(data["identity"]["medium"], "copper")
                self.assertNotIn("registers read mmd 31 0x030E", data["commands"])
                if name == "hard":
                    for field, value in (("sor1", 0x0BE3), ("sor1", 0x0FC3), ("sor1", 0x0FE1),
                                         ("sor1", 0x0DE3 | 0x10), ("sor2", 2), ("sor2", 8)):
                        records = decoded(raw)
                        reset = next(r for r in records if r.cmd == "recovery.reset" and r.state == "terminal")
                        reset.fields[field] = str(value)
                        self.assertNotEqual(replay(data, records), "PASS", (field, value))

    def test_p22_reset_replay_checks_declared_rmii_role(self):
        for role, opposite in (("leader", 0x0FF3), ("follower", 0x0FE3)):
            args = ("--fixture-variant", "DP83822IF", "--variant", "DP83822IF", "--medium", "copper",
                    "--interface", "RMII", "--operating-mode", "none", "--rmii-role", role,
                    "--fixture-rmii-role", role)
            code, data, raw = self.run_case("hard", "-p22-" + role, args)
            self.assertEqual((code, data["verdict"]), (0, "PASS"))
            records = decoded(raw)
            reset = next(row for row in records if row.cmd == "recovery.reset" and row.state == "terminal")
            reset.fields["sor1"] = str(opposite)
            self.assertNotEqual(replay(data, records), "PASS")

    def test_p25_roles_and_exact_part_replay(self):
        for role, other in (("leader", "follower"), ("follower", "leader")):
            args = ("--fixture-variant", "DP83825I", "--variant", "DP83825I", "--operating-mode", "none",
                    "--fixture-rmii-role", role, "--rmii-role", role)
            for name in ("observe", "cold-boot", "pcs", "hard", "restart", "10base-te", "forced-100-half"):
                with self.subTest(role=role, case=name):
                    result, data, raw = self.run_case(name, "-825-" + role, args)
                    self.assertEqual((result, data["verdict"]), (0, "PASS"), (data["issues"], data["cases"]))
                    self.assertEqual(replay(data, decoded(raw)), "PASS")
                    self.assertNotIn("registers read mmd 31 0x030E", data["commands"])
                    self.assertEqual(data["identity"]["rmii_role"], role)
                    source = next(row for row in decoded(raw) if row.cmd == "connection.identity")
                    self.assertEqual((source.fields["model"], source.fields["revision"], source.fields["mode"]),
                                     ("20", "0", "unknown"))
                    for key, value in (("rcsr_valid", "0"), ("sor1_valid", "0"), ("straps_stale", "1"),
                                       ("rcsr", str(int(source.fields["rcsr"]) ^ 128)),
                                       ("sor1", str(int(source.fields["sor1"]) ^ 8))):
                        changed = decoded(raw)
                        current = next(row for row in changed if row.cmd == "connection.identity")
                        current.fields[key] = value
                        self.assertNotEqual(replay(data, changed), "PASS", key)
                    if name == "10base-te":
                        # Tables 7-7/8 prohibit local remote fault while allowing
                        # the partner to advertise it in its own base page.
                        for field in ("anar", "anlpar"):
                            changed = decoded(raw)
                            link = next(row for row in changed if row.cmd in ("link.read", "link.partner")
                                        and row.fields.get("partner_valid") == "1")
                            link.fields[field] = str(int(link.fields[field]) | 0x2000)
                            self.assertEqual(replay(data, changed) == "PASS", field == "anlpar", field)
            result, data, _ = self.run_case("observe", "-wrong-role-" + role, args + ("--rmii-role", other))
            self.assertEqual(result, 2)
            self.assertIn("identity mismatch: rmii_role", " ".join(data["issues"]))
            self.assertEqual(len(data["commands"]), 1)

    def test_reset_shape_before_and_after_session_identity(self):
        _, p25, p25_raw = self.run_case("hard", "-825-prefix", (
            "--fixture-variant", "DP83825I", "--variant", "DP83825I", "--operating-mode", "none",
            "--fixture-rmii-role", "leader", "--rmii-role", "leader"))
        p26, p26_raw = self.positives["hard"]
        for data, raw, prior in ((p25, p25_raw, p26_raw), (p26, p26_raw, p25_raw)):
            with self.subTest(variant=data["expectations"]["variant"]):
                previous = next(r for r in decoded(prior) if r.cmd == "recovery.reset" and r.state == "terminal")
                self.assertEqual(replay(data, [previous, *decoded(raw)]), "PASS")
                malformed = deepcopy(previous)
                del malformed.fields["sor1_valid"]
                self.assertNotEqual(replay(data, [malformed, *decoded(raw)]), "PASS")
                rows = decoded(raw)
                bound = next(r for r in rows if r.cmd == "recovery.reset" and r.state == "terminal")
                for field in ("rcsr_valid", "rcsr"):
                    if field in previous.fields:
                        bound.fields[field] = previous.fields[field]
                    else:
                        del bound.fields[field]
                self.assertNotEqual(replay(data, rows), "PASS")

    def test_a_campaigns_replay_link_reset_and_recovery(self):
        for grade in ("DP83826AI", "DP83826AE"):
            for name in CASES:
                if name in ("observe", "int-pin", "fiber-refresh"):
                    continue
                with self.subTest(grade=grade, case=name):
                    args = ("--fixture-variant", grade, "--variant", grade)
                    result, data, raw = self.run_case(name, "-" + grade, args)
                    self.assertEqual((result, data["verdict"]), (0, "PASS"), data["cases"])
                    self.assertEqual(replay(data, decoded(raw)), "PASS")

    def test_optical_epoch_and_input_changes_do_not_replay_as_success(self):
        data, raw = self.positives["fiber-refresh"]
        for expected, altered in ((b"first=0 second_valid=1 second=4", b"first=4 second_valid=1 second=4"),
                                  (b"sample_token=2 ", b"sample_token=9 "), (b"cr2=16514", b"cr2=130"),
                                  (b"boot_fx=1 sd_strap=0", b"boot_fx=0 sd_strap=0"),
                                  (b"change_tracked=0", b"change_tracked=1")):
            with self.subTest(altered=altered):
                changed = raw.replace(expected, altered)
                self.assertNotEqual(raw, changed)
                try:
                    rows = decoded(changed)
                except ProtocolError:
                    continue
                self.assertNotEqual(replay(data, rows), "PASS")

    def test_optical_sample_time_belongs_to_the_refresh(self):
        data, raw = self.positives["fiber-refresh"]
        rows = decoded(raw)
        admitted, terminal = [r for r in rows if r.cmd == "fiber.refresh"]
        sample = next(r for r in rows if r.cmd == "fiber.sample")
        earliest = int(admitted.fields["time_us"]) + 1000
        latest = int(terminal.fields["time_us"]) + 1
        self.assertLess(earliest, latest)
        for instant, expected in ((0, "FAIL"), (earliest - 1, "FAIL"), (earliest, "PASS"),
                                  (latest, "PASS"), (latest + 1, "FAIL")):
            with self.subTest(instant=instant):
                sample.fields["observed_us"] = str(instant)
                self.assertEqual(replay(data, rows), expected)
        admitted.fields["deadline_us"] = terminal.fields["deadline_us"] = str(latest)
        sample.fields["observed_us"] = str(latest)
        self.assertEqual(replay(data, rows), "FAIL")

    def test_optical_suite_rejects_copper_and_replays_software_selection(self):
        opts = ("--variant", "DP83822HF", "--fixture-variant", "DP83822HF", "--operating-mode", "none",
                "--fixture-medium", "fiber", "--medium", "fiber", "--rmii-role", "leader",
                "--fixture-rmii-role", "leader", "--fixture-boot-medium", "copper", "--boot-medium", "copper")
        outcome, receipt, raw = self.run_case("fiber-refresh", "-software", opts)
        self.assertEqual((outcome, receipt["verdict"], replay(receipt, decoded(raw))), (0, "PASS", "PASS"))
        for name in ("owned-apply", "10base-te", "unplug-replug"):
            outcome, receipt, raw = self.run_case(name, "-fiber", opts)
            self.assertNotEqual(outcome, 0)
            self.assertEqual(receipt["commands"], ["session " + NONCE])
            self.assertEqual(receipt["cases"][0]["verdict"], "BLOCKED")

    def test_forged_aggregate_and_intervention_order_are_rejected(self):
        data, raw = self.positives["unplug-replug"]
        name = "forged"
        path = self.folder / (name + ".json")
        path.with_suffix(".txt").write_bytes(raw)
        for mutate in (
            lambda result: result["cases"].clear(),
            lambda result: result["commands"].pop(),
            lambda result: result["campaign"]["interventions"].reverse(),
            lambda result: result["campaign"]["interventions"].pop(),
            lambda result: result["campaign"]["interventions"][0].update(after_req=1),
            lambda result: result["campaign"]["interventions"][0].update(elapsed_ms=20001),
            lambda result: result["campaign"]["interventions"][0].update(
                elapsed_ms=result["campaign"]["interventions"][0]["budget_ms"]),
            lambda result: result["cases"][0]["restoration"].update(required=False),
        ):
            changed = deepcopy(data)
            changed["run"] = name
            mutate(changed)
            path.write_text(json.dumps(changed), encoding="utf-8")
            with self.assertRaises((EvidenceError, ProtocolError)):
                runner.verify(path)
        for line in row_lines(raw):
            if b"observation=down " not in line:
                continue
            for altered in (b"", line + line, line.replace(b"partner_valid=0 ", b"partner_valid=1 ")):
                changed_raw = raw.replace(line, altered, 1)
                path.with_suffix(".txt").write_bytes(changed_raw)
                path.write_text(json.dumps({**data, "run": name, "transcript": {
                    "length": len(changed_raw), "sha256": hashlib.sha256(changed_raw).hexdigest(),
                    "truncated": False}}), encoding="utf-8")
                with self.assertRaises((EvidenceError, ProtocolError)):
                    runner.verify(path)
            break

    def test_legal_valued_contradictions_fail(self):
        for name, command, old, new in (
            ("observe", b"cmd=cached.transport ", b"controller_reusable=1", b"controller_reusable=0"),
            ("observe", b"cmd=registers.write ", b"reason=range", b"reason=profile"),
            ("pcs", b"state=terminal ", b"requested_reset=pcs", b"requested_reset=hard"),
            ("hard", b"state=terminal ", b"persistent_restored=1", b"persistent_restored=0"),
            ("restart", b"state=terminal ", b"straps_stale=0", b"straps_stale=1"),
            ("100-full-only", b"cmd=link.partner ", b"pause_rx=1", b"pause_rx=0"),
            ("100-full-only", b"cmd=link.partner ", b"partner_valid=1", b"partner_valid=0"),
            ("forced-100-half", b"cmd=link.read ", b"duplex=half", b"duplex=full"),
            ("owned-apply", b"cmd=configuration.observed ", b"flags=3\r\n", b"flags=1\r\n"),
            ("wrong-policy", b"cmd=link.read ", b"policy_mask=8", b"policy_mask=1"),
            ("10base-te", b"cmd=registers.read ", b"value=19008", b"value=33792"),
        ):
            data, raw = self.positives[name]
            line = next(x for x in row_lines(raw) if command in x and old in x)
            changed = raw.replace(line, line.replace(old, new, 1), 1)
            self.assertNotEqual(replay(data, decoded(changed)), "PASS", (name, old))

    def test_missing_partner_firmware_and_denied_mutation(self):
        for name, suffix, extra, peer, expected, wanted in (
            ("owned-apply", "-denied", ("--fixture-deny-maintenance",), None, 1, "FAIL"),
            ("100-full-only", "-wrong-peer", (), "an-10-half", 2, "NOT RUN"),
            ("observe", "-wrong-build", ("--fixture-identity", "1234567"), None, 2, "INCONCLUSIVE"),
            ("observe", "-concurrent", ("--polling", "concurrent"), None, 2, "BLOCKED"),
            ("int-pin", "", (), None, 2, "BLOCKED"),
        ):
            with self.subTest(case=name, suffix=suffix):
                result, data, _ = self.run_case(name, suffix, extra, peer)
                self.assertEqual((result, data["cases"][0]["verdict"]), (expected, wanted), data)
                self.assertNotIn("configuration apply an 15 asymmetric mdix 3", data["commands"])
                if suffix == "-denied":
                    self.assertEqual(data["cases"][0]["primary"]["code"], "BUSY")
                    self.assertEqual(data["commands"].count("configuration apply an 9 symmetric auto 2"), 1)
        result, data, _ = self.run_case("cold-boot", "-no-boot-record", ("--power-record", ""))
        self.assertEqual((result, data["cases"][0]["verdict"]), (2, "NOT RUN"))

    def test_partial_apply_preserves_primary_and_requires_separate_restore(self):
        send = runner.FixtureProcess.send

        def issue(fixture, line, deadline=None):
            if line == b"configuration apply an 9 symmetric auto 2\n":
                send(fixture, b"$fail-next 7\n", deadline)
            return send(fixture, line, deadline)

        with patch.object(runner.FixtureProcess, "send", issue):
            for suffix, flags, recovery in (("-unsafe", (), "FAIL"), ("-restore", ("--reinitialize",), "PASS")):
                result, data, raw = self.run_case("owned-apply", suffix, flags)
                self.assertEqual(result, 1, data)
                row = data["cases"][0]
                self.assertEqual(row["primary"], {"code": "MDIO_ERROR", "detail": -43})
                self.assertEqual(row["restoration"]["verdict"], recovery, row)
                self.assertIn(b"mutation_possible=1 cleanup_owed=1", raw)
                self.assertEqual("connection initialize none" in data["commands"], bool(flags))
                self.assertEqual(runner.verify(self.folder / ("owned-apply" + suffix + ".json")), data)

    def test_vod_drift_requires_a_separate_reinitialization_grant(self):
        send = runner.FixtureProcess.send

        def lose_vod(fixture, line, deadline=None):
            if line == b"registers read mmd 31 0x030E\n":
                send(fixture, b"$lose-vod\n", deadline)
            return send(fixture, line, deadline)

        for grant, expected in (((), "NOT RUN"), (("--reinitialize",), "PASS")):
            suffix = "-vod-authorized" if grant else "-vod-denied"
            with self.subTest(grant=grant), patch.object(runner.FixtureProcess, "send", lose_vod):
                code, data, raw = self.run_case("10base-te", suffix, grant)
                self.assertIn(b"value=33792", raw)
                row, = data["cases"]
                self.assertEqual((code, data["verdict"], row["verdict"]), (1, "FAIL", "FAIL"))
                self.assertIn("VOD initialization readback", row["message"])
                self.assertEqual(row["restoration"], {"required": True, "verdict": expected})
                commands = data["commands"]
                self.assertEqual(commands.count("connection initialize none"), int(bool(grant)))
                self.assertEqual(commands.count("configuration apply an 15 asymmetric mdix 3"), int(bool(grant)))
                self.assertEqual(runner.verify(self.folder / ("10base-te" + suffix + ".json")), data)

    def test_optical_failure_survives_an_interrupted_sample(self):
        send = runner.FixtureProcess.send

        def interrupt_sample(fixture, line, deadline=None):
            if line == b"fiber refresh 1000\n":
                send(fixture, b"$fail-next 1\n", deadline)
            if line == b"fiber sample\n":
                raise KeyboardInterrupt
            return send(fixture, line, deadline)

        with patch.object(runner.FixtureProcess, "send", interrupt_sample):
            code, data, raw = self.run_case("fiber-refresh", "-lost-sample")
        self.assertIn(b"primary=MDIO_ERROR detail=-43 ", raw)
        self.assertEqual((code, data["verdict"]), (130, "FAIL"))
        row, = data["cases"]
        self.assertEqual(row["verdict"], "FAIL")
        self.assertEqual(row["primary"], {"code": "MDIO_ERROR", "detail": -43})
        self.assertEqual(row["restoration"], {"required": True, "verdict": "NOT RUN"})
        self.assertEqual(runner.verify(self.folder / "fiber-refresh-lost-sample.json"), data)

    def test_failed_restore_does_not_replace_the_successful_primary(self):
        send = runner.FixtureProcess.send
        for case, command, occurrence in (
            ("owned-apply", b"configuration apply an 15 asymmetric mdix 3\n", 1),
            ("hard", b"configuration verify\n", 2),
            ("fiber-refresh", b"configuration verify\n", 1),
        ):
            seen = 0

            def fail_cleanup(fixture, line, deadline=None):
                nonlocal seen
                if line == command:
                    seen += 1
                    if seen == occurrence:
                        send(fixture, b"$fail-next 1\n", deadline)
                return send(fixture, line, deadline)

            with self.subTest(case=case), patch.object(runner.FixtureProcess, "send", fail_cleanup):
                code, data, raw = self.run_case(case, "-failed-cleanup")
                self.assertEqual(seen, occurrence)
                self.assertIn(b"primary=MDIO_ERROR detail=-43 ", raw)
                row, = data["cases"]
                self.assertEqual((row["verdict"], row["primary"]), ("PASS", {"code": "OK", "detail": 0}))
                self.assertEqual(row["restoration"], {"required": True, "verdict": "FAIL"})
                self.assertEqual((code, data["verdict"]), (1, "FAIL"))
                self.assertEqual(runner.verify(self.folder / f"{case}-failed-cleanup.json"), data)

    def test_mode_soak_primary_is_the_apply_result(self):
        code, data, raw = self.run_case("forced-100-half", "-soak",
                                        ("--soak-count", "2", "--soak-duration-ms", "8000", "--timeout", "15"))
        self.assertEqual(code, 0, data["issues"])
        self.assertIn(b"cmd=application.status op=0 state=terminal primary=UNSUPPORTED ", raw)
        self.assertEqual([row["primary"] for row in data["cases"]], [{"code": "OK", "detail": 0}] * 2)
        path = self.folder / "forced-100-half-soak.json"
        self.assertEqual(runner.verify(path), data)
        data["cases"][0]["primary"]["code"] = "UNSUPPORTED"
        path.write_text(json.dumps(data), encoding="utf-8")
        with self.assertRaises(EvidenceError):
            runner.verify(path)

    def test_uncertain_intervention_gets_separate_bounded_recovery(self):
        receipt = runner.intervention
        for outcome in ("timed_out", "declined"):
            def perform(session, step, source, deadline, act):
                def actor(action, until):
                    observed = act(action, until)
                    return outcome if action == "unplug" else observed
                return receipt(session, step, source, deadline, actor)

            with patch.object(runner, "intervention", perform):
                code, data, _ = self.run_case("unplug-replug", "-" + outcome)
            self.assertEqual((code, data["cases"][0]["verdict"]), (2, "INCONCLUSIVE"))
            self.assertEqual(data["cases"][0]["restoration"]["verdict"], "PASS")
            self.assertEqual([(row["action"], row["outcome"], row["cleanup"])
                              for row in data["campaign"]["interventions"]],
                             [("unplug", outcome, False), ("replug", "acknowledged", True)])
            self.assertEqual(runner.verify(self.folder / f"unplug-replug-{outcome}.json"), data)

    def test_mirror_loss_first_seen_on_cleanup_replug(self):
        receipt = runner.intervention
        send = runner.FixtureProcess.send

        def decline(session, step, source, deadline, act):
            return receipt(session, step, source, deadline,
                           (lambda *_: "declined") if step.action == "unplug" else act)

        def lose(fixture, line, deadline=None):
            if line == b"$campaign-peer an-100-full\n":
                send(fixture, b"$lose-mirror\n", deadline)
            return send(fixture, line, deadline)

        for allowed in (False, True):
            suffix = f"-replug-loss-{allowed}"
            with patch.object(runner, "intervention", decline), patch.object(runner.FixtureProcess, "send", lose):
                code, data, raw = self.run_case("unplug-replug", suffix, ("--reinitialize",) if allowed else ())
            row, = data["cases"]
            self.assertEqual((code, row["verdict"], row["restoration"]["verdict"]), (1, "INCONCLUSIVE", "FAIL"))
            self.assertIn("unplug: declined", row["message"])
            self.assertIn("link read 8 did not complete cleanly", row["message"])
            self.assertIn(b"primary=INVALID_CONFIG detail=9 ", raw)
            self.assertEqual(data["commands"].count("connection initialize none"), int(allowed))
            if allowed:
                self.assertIn("Saved profile restored and verified", row["message"])
                self.assertEqual(data["commands"][-7:-3], ["configuration apply an 15 asymmetric mdix 3",
                                                          "configuration verify", "configuration desired",
                                                          "configuration observed"])
            else:
                self.assertIn("was not restored", row["message"])
                self.assertNotIn("configuration apply an 15 asymmetric mdix 3", data["commands"])
            self.assertEqual(data, runner.verify(self.folder / f"unplug-replug{suffix}.json"))

    def test_saved_apply_invalidation_is_recovered_at_most_once(self):
        send = runner.FixtureProcess.send
        saved = "configuration apply an 15 asymmetric mdix 3"
        for allowed, repeated in ((False, False), (True, False), (True, True)):
            losses = 0

            def lose(fixture, line, deadline=None):
                nonlocal losses
                if line == (saved + "\n").encode() and (not losses or repeated):
                    send(fixture, b"$lose-mirror\n", deadline)
                    losses += 1
                return send(fixture, line, deadline)

            suffix = f"-apply-loss-{allowed}-{repeated}"
            with patch.object(runner.FixtureProcess, "send", lose):
                code, data, raw = self.run_case("owned-apply", suffix, ("--reinitialize",) if allowed else ())
            row, = data["cases"]
            self.assertEqual((code, row["verdict"], row["primary"]), (1, "FAIL", {"code": "INVALID_CONFIG", "detail": 9}))
            self.assertEqual(row["restoration"]["verdict"], "FAIL" if repeated else "PASS" if allowed else "NOT RUN")
            commands = data["commands"]
            self.assertEqual(commands.count("connection initialize none"), int(allowed))
            self.assertEqual(commands.count(saved), 1 + int(allowed))
            if allowed:
                at = commands.index(saved) + 1
                self.assertEqual(commands[at:at + 6], ["application status", "cached transport", "cached operation",
                                                       "configuration desired", "connection initialize none", saved])
                if not repeated:
                    # A possible write or unrelated error cannot authorize this retry.
                    for field, value in (("mutation_possible", "1"), ("detail", "10"), ("cleanup_owed", "1")):
                        rows = decoded(raw)
                        failed = next(r for r in rows if r.primary == "INVALID_CONFIG")
                        failed.fields[field] = value
                        self.assertEqual(replay(data, rows), "INCONCLUSIVE")
            else:
                self.assertIn("was not restored", row["message"])
            self.assertEqual(data, runner.verify(self.folder / f"owned-apply{suffix}.json"))

    def test_long_peer_waits_leave_room_for_guarded_restoration(self):
        send = runner.FixtureProcess.send
        for fault in ("late-apply", "last-read"):
            polls = 0
            lost = False

            def delay(fixture, line, deadline=None):
                nonlocal polls, lost
                if line == b"link read 8\n":
                    polls += 1
                    # Exhaust all three primary waits. Keep the cleanup peer down.
                    up = polls == 8 or 9 <= polls <= 15 or polls == 24
                    send(fixture, b"$campaign-peer an-100-full\n" if up else b"$campaign-peer open\n", deadline)
                    if fault == "last-read" and polls == 24:
                        send(fixture, b"$fail-next 1\n", deadline)
                if fault == "late-apply" and not lost and line == b"configuration apply an 15 asymmetric mdix 3\n":
                    send(fixture, b"$lose-mirror\n", deadline)
                    lost = True
                return send(fixture, line, deadline)

            with patch.object(runner.FixtureProcess, "send", delay):
                code, data, _ = self.run_case("unplug-replug", "-" + fault, ("--reinitialize",))
            row, = data["cases"]
            self.assertEqual((code, data["issues"], row["verdict"]), (1, [], "FAIL"), row)
            self.assertTrue(data["complete"])
            self.assertEqual(data["commands"][-3:], ["cached operation", "application status", "cached health"])
            if fault == "late-apply":
                self.assertEqual((polls, len(data["commands"])), (24, 64))
                self.assertEqual(row["restoration"]["verdict"], "PASS")
                self.assertEqual(row["primary"], {"code": "INVALID_CONFIG", "detail": 9})
            else:
                self.assertGreater(polls, 24)
                self.assertLessEqual(len(data["commands"]), 64)
                self.assertIn("reserve saved-profile restoration", row["message"])
                self.assertEqual(row["primary"]["code"], "MDIO_ERROR")
            self.assertEqual(data, runner.verify(self.folder / f"unplug-replug-{fault}.json"))

    def test_real_link_bookend_change_can_retry_within_the_observation_budget(self):
        send = runner.FixtureProcess.send

        def inject(fixture, line, deadline=None):
            if line == b"$campaign-peer-delayed an-100-full\n":
                line = b"$campaign-peer-change an-100-full\n"
            return send(fixture, line, deadline)

        with patch.object(runner.FixtureProcess, "send", inject):
            code, data, raw = self.run_case("bounded-recovery", "-bookends")
        self.assertEqual(code, 0, data)
        self.assertEqual(data["commands"].count("link read 8"), 4)
        self.assertEqual(runner.verify(self.folder / "bounded-recovery-bookends.json"), data)
        row = next(line for line in row_lines(raw) if b"primary=BUSY detail=6 " in line)
        self.assertIn(b"observation=unavailable valid=0 stale=1", row)
        for change in (row.replace(b"primary=BUSY detail=6 ", b"primary=BUSY detail=3 "),
                       row.replace(b"observation=unavailable valid=0 ", b"observation=unavailable valid=1 ")):
            self.assertNotEqual(replay(data, decoded(raw.replace(row, change, 1))), "PASS")

    def test_offline_transcript_uses_the_same_intervention_receipts(self):
        data, _ = self.positives["peer-reset"]
        receipts = self.folder / "interventions.json"
        receipts.write_text(json.dumps(data["campaign"]["interventions"]), encoding="utf-8")
        args = ["verify-transcript", str(self.folder / "peer-reset.txt"), "--suite", "campaign", "--case", "peer-reset",
                "--target", "host", "--backend", "sim-mdio", "--variant", "DP83826I", "--interface", "RMII",
                "--address", "1", "--firmware", REVISION, "--clock", "simulated", "--console", "host-stdio", "--baud", "0",
                "--operating-mode", "enhanced", "--polling", "exclusive", "--board", "compiled-P50",
                "--authorization", "offline-qualification", "--peer", "simulated-peer", "--cable", "simulated-cable",
                "--peer-profile", "an-100-full", "--port-mirror", "mirrored", "--nonce", NONCE, "--out-dir", str(self.folder)]
        with contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()):
            self.assertEqual(runner.main(args + ["--run", "missing-interventions"]), 2)
            self.assertEqual(runner.main(args + ["--run", "offline-replay", "--interventions", str(receipts)]), 0)
        self.assertEqual(runner.verify(self.folder / "offline-replay.json")["cases"], data["cases"])

    def serial_case(self, case, run, *, app="traffic=0 maintenance=1", failure_at=None,
                    late=False, extra=()):
        data, raw = self.positives[case]
        requests = {}
        for line in row_lines(device_identity(raw)):
            (record,) = decoded(line)
            if record.cmd == "application.status":
                line = line.replace(b"primary=UNSUPPORTED ", b"primary=OK ").replace(
                    b"reason=none\r\n", b"reason=none installed=1 " + app.encode("ascii") +
                    b" retired=0 shutdown=0 carrier=0 ip=0.0.0.0 events=0\r\n")
            requests[record.req] = requests.get(record.req, b"") + line

        class CampaignPort(Port):
            def write(self, line):
                index = len(self.lines)
                if line != (data["commands"][index] + "\n").encode("ascii"):
                    raise AssertionError(f"unexpected serial command {line!r}")
                self.lines.append(line)
                if index == failure_at and not late:
                    return 5
                self.rx.extend(requests[index + 1])
                return len(line)

        port = None

        def factory(**options):
            nonlocal port
            port = CampaignPort(**options)
            return port

        read = runner.SerialPort.read

        def deliver(serial, size, deadline, retain):
            if late and len(port.lines) == failure_at + 1:
                fragment = port.read(size)
                retain(fragment)
                raise runner.ReplyTimeout("late partial mutation receipt", fragment)
            return read(serial, size, deadline, retain)

        # The driver queues whole replies synchronously. As in run_passive_replay,
        # use one idle poll for the tail so a worker won't race the final tick.
        tail_seconds = 0.25
        args = serial_arguments(self.folder, run) + [
            "--suite", "campaign", "--case", case, "--clock", "simulated", "--operating-mode", "enhanced",
            # A campaign command may return several records in 23-byte simulated reads.
            "--polling", "exclusive", "--command-timeout", "1.5", "--session-timeout", "10",
            # Use the runner's ordinary publication budget. Syncing the transcript
            # alone can exceed the short stall probe's 450 ms on Windows.
            "--duration", "4", "--cleanup-timeout", "3", "--finalize-timeout", "2",
            "--tail-timeout", str(tail_seconds),
        ]
        if CASES[case].peer:
            args += ["--peer", "injected-peer", "--peer-profile", CASES[case].peer, "--cable", "injected-cable"]
        with (patch.object(runner, "IDLE_POLL", tail_seconds),
              patch.object(runner, "operator_acknowledgment", return_value="acknowledged") as acknowledge,
              patch.object(runner.SerialPort, "read", deliver)):
            code, _, err = invoke(args + list(extra), factory)
        receipt = runner.verify(self.folder / (run + ".json"))
        return code, err, receipt, port.lines, acknowledge.call_count

    def test_injected_serial_runs_the_complete_case_without_fixture_controls(self):
        code, err, receipt, _, acknowledgments = self.serial_case("unplug-replug", "injected-campaign")
        self.assertEqual(code, 0, err)
        self.assertEqual(acknowledgments, 2)
        self.assertEqual([x["source"] for x in receipt["campaign"]["interventions"]], ["operator", "operator"])
        self.assertEqual(receipt["scope"], "serial_session")

    def test_injected_serial_cold_boot_needs_stop_for_exclusive_vod_read(self):
        extra = ("--power-record", "simulated-independent-power-sequence", "--previous-boot", "0")
        for polling, status, verdict in (("exclusive", 2, "BLOCKED"), ("concurrent", 0, "PASS")):
            with self.subTest(polling=polling):
                code, err, data, lines, _ = self.serial_case(
                    "cold-boot", "injected-cold-" + polling, app="traffic=1 maintenance=0",
                    extra=(*extra, "--polling", polling))
                self.assertEqual((code, data["cases"][0]["verdict"]), (status, verdict), err)
                self.assertFalse(any(line.startswith(b"registers read ") for line in lines))

    def test_framing_loss_during_mutation_or_cleanup_stops_serial_writes(self):
        commands = self.positives["owned-apply"][0]["commands"]
        apply = commands.index("configuration apply an 9 symmetric auto 2")
        restore = commands.index("configuration apply an 15 asymmetric mdix 3")
        for name, at, late, expected_restoration in (
            ("short-apply", apply, False, "NOT RUN"),
            ("late-apply", apply, True, "NOT RUN"),
            ("short-restore", restore, False, "INCONCLUSIVE"),
        ):
            with self.subTest(name=name):
                code, err, data, lines, _ = self.serial_case("owned-apply", name, failure_at=at, late=late)
                self.assertEqual((code, data["verdict"]), (2, "INCONCLUSIVE"), err)
                self.assertEqual(lines, [(item + "\n").encode("ascii") for item in commands[:at + 1]])
                self.assertEqual(data["cases"][0]["restoration"]["verdict"], expected_restoration)
                self.assertEqual(data["cases"][0]["primary"],
                                 {"code": "OK", "detail": 0} if at == restore else None)
                self.assertIn("restoration was not proved", data["cases"][0]["message"])
                if late:
                    self.assertIn("incomplete record", data["serial"]["recovery"]["detail"])
                else:
                    self.assertTrue(data["serial"]["framing_uncertain"])

    def test_vod_trace_from_real_core(self):
        proc = subprocess.run([str(FIXTURE), "--campaign", "enhanced", "--campaign-peer", "an-10-half", "--trace-writes"],
                              input=b"registers read mmd 31 0x030E\n", capture_output=True, check=True, timeout=5)
        writes = [line for line in proc.stderr.splitlines() if line.startswith(b"mdio-write ")]
        vod, advertisement, restart = (writes.index(line) for line in
                                       (b"mdio-write 1f 030e 4a40", b"mdio-write 1f 0004 09e1",
                                        b"mdio-write 1f 0000 1200"))
        self.assertLess(vod, advertisement)
        self.assertLess(advertisement, restart)
        self.assertIn(b"address=782 devad=31 value=19008", proc.stdout)


if __name__ == "__main__":
    if "--fixture" in sys.argv:
        at = sys.argv.index("--fixture")
        FIXTURE = Path(sys.argv[at + 1]).resolve()
        del sys.argv[at:at + 2]
    if "--work-dir" in sys.argv:
        at = sys.argv.index("--work-dir")
        WORK = Path(sys.argv[at + 1]).resolve()
        del sys.argv[at:at + 2]
    unittest.main()
