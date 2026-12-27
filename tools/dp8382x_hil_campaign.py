"""DP8382x campaign plans and assertions shared by every runner backend."""

from dataclasses import dataclass, replace
from functools import cache
import ipaddress

if __package__:
    from .dp8382x_hil_protocol import (
        COMMON_FIELDS, DP83822, PHY_ID2, TERMINAL_STATUS, U32_MAX, U64_MAX, ProtocolError, dp83822_straps_match, identity, integer,
    )
    from .dp8382x_hil_serial import fixture_identifier
else:
    from dp8382x_hil_protocol import (
        COMMON_FIELDS, DP83822, PHY_ID2, TERMINAL_STATUS, U32_MAX, U64_MAX, ProtocolError, dp83822_straps_match, identity, integer,
    )
    from dp8382x_hil_serial import fixture_identifier


MAX_COMMANDS = 64
MAX_INTERVENTIONS = 4
I32 = (-2**31, 2**31 - 1)
BIT = ("0", "1")
WORD = (0, 65535)
SPEED = ("0", "10", "100")
DUPLEX = ("unknown", "half", "full")
NEGOTIATION = ("unknown", "disabled", "in_progress", "complete")
TRUST = ("UNKNOWN", "DIRTY", "VERIFIED")
OBSERVATION_CHANGED = 6  # BusyDetail::OBSERVATION_CHANGED in Status.h
DEVICE_INVALIDATED = 9  # ConfigDetail::DEVICE_INVALIDATED in Status.h
TECHNOLOGIES = {1: (10, "half"), 2: (10, "full"), 4: (100, "half"), 8: (100, "full")}
BASIC = "dp8382x_basic"
OWNER = "dp8382x_owner"
MIRROR_MASK = 0x0060  # CR3 pair and polarity swap.
SWAP_FLAGS = 0x1A  # CLI coupled swap (2) or either DP83822 independent swap (8, 16).


@dataclass(frozen=True)
class Command:
    """Known input line and its allowed response form."""

    text: str
    form: str = "terminal"
    cleanup: bool = False
    delay: float = 0

    @property
    def name(self):
        return ".".join(self.text.split()[:2]) if not self.text.startswith("session ") else "session"


@dataclass(frozen=True)
class Profile:
    mode: str
    modes: int
    speed: int
    duplex: str
    pause_sym: int = 0
    pause_asym: int = 0
    pair: str = "auto"
    flags: int = 0

    def apply(self):
        if self.mode == "an":
            pause = ("none", "asymmetric", "symmetric", "both")[2 * self.pause_sym + self.pause_asym]
            return f"configuration apply an {self.modes} {pause} {self.pair} {self.flags}"
        return f"configuration apply forced {self.speed} {self.duplex} {self.pair} {self.flags}"

    @classmethod
    def read(cls, fields):
        return cls(fields["mode"], int(fields["modes"]), int(fields["speed_mbps"]), fields["duplex"],
                   int(fields["pause_sym"]), int(fields["pause_asym"]), fields["pair"], int(fields["flags"]))

    def replayable(self, robust_optional=False, p22=False):
        if p22:
            swap = self.flags & 0x1A
            timer = (self.flags >> 8) & 3
            fast_an, fast_mdix = bool(self.flags & 128), bool(self.flags & 64)
            if (swap not in (0, 2, 8, 16) or timer == 3 or (timer and not fast_an) or
                    (fast_an and self.mode != "an") or (self.flags & 32 and self.mode != "an") or
                    (fast_mdix and (self.mode, self.speed, self.pair) != ("forced", 100, "auto")) or
                    bool(self.flags & 2048) != (fast_an or fast_mdix)):
                return False
        if self.mode == "an":
            return self.modes > 0 and (self.speed, self.duplex) == (0, "unknown") and self.pair != "unknown"
        return (self.mode == "forced" and self.modes == self.pause_sym == self.pause_asym == 0 and
                self.pair != "unknown" and self.duplex in ("half", "full") and self.speed in (10, 100) and (robust_optional or self.flags & 1) and
                (self.speed == 100 or not self.flags & 4))


def an(mask, sym=0, asym=0):
    return Profile("an", mask, 0, "unknown", sym, asym)


@dataclass(frozen=True)
class Case:
    """A single explicitly selected case with an independent artifact verdict."""

    id: str
    group: str
    fixture: str
    target: Profile | None = None
    peer: str = ""
    resolved: int = 0
    partner_modes: int = 0
    partner_pause: int = 0
    reset: str = ""
    fault: str = ""
    policy: int = 0
    feature_mutation: bool = False

    @property
    def mutation(self):
        return bool(self.reset or self.target or self.feature_mutation)


CASES = {
    row.id: row for row in (
        Case("fiber-refresh", "observation", "declared IF/HF optical profile and stopped management owner",
             feature_mutation=True),
        Case("observe", "observation", "board and exclusive management owner"),
        Case("cold-boot", "observation", "authorized power/boot record and prior boot"),
        Case("int-pin", "observation", "wired INT pin and identified edge instrument"),
        Case("owned-apply", "configuration", "board in maintenance", an(9, 1)),
        Case("pcs", "configuration", "board in maintenance", reset="pcs"),
        Case("hard", "configuration", "board in maintenance", reset="hard"),
        Case("restart", "configuration", "board in maintenance", reset="restart"),
        Case("10base-te", "modes", "10 Mbit/s AN peer", an(1), "an-10-half", 1, 1),
        Case("100-full-only", "modes", "configurable AN peer with asymmetric pause",
             an(8, 1, 1), "an-100-full-asym", 8, 8, 2),
        Case("absent-peer", "faults", "declared open copper connection", an(8), "open", fault="down"),
        Case("wrong-policy", "faults", "AN peer restricted to 10/half", an(9), "an-10-half", 1, 1,
             fault="wrong_policy", policy=8),
        Case("no-common", "faults", "AN-only 10/half peer without fallback",
             an(8), "an-10-half", fault="no-common"),
        Case("unplug-replug", "faults", "100/full AN peer and removable cable",
             an(8), "an-100-full", 8, 8, fault="unplug"),
        Case("peer-reset", "faults", "100/full AN peer with controlled reset hold/release",
             an(8), "an-100-full", 8, 8, fault="hold-peer-reset"),
        Case("bounded-recovery", "faults", "100/full AN peer with observable reacquisition",
             an(8), "an-100-full", 8, 8, fault="unplug"),
    )
}
for mask, (speed, duplex) in TECHNOLOGIES.items():
    name = f"{speed}-{duplex}"
    CASES["an-" + name] = Case("an-" + name, "modes", "AN peer with matching restricted modes",
                              an(mask), "an-" + name, mask, mask)
    CASES["forced-" + name] = Case("forced-" + name, "modes", "matched forced copper peer",
                                  Profile("forced", 0, speed, duplex, flags=1), "forced-" + name, mask)

RECOVERY_ACTIONS = {"unplug": "replug", "hold-peer-reset": "release-peer-reset"}
FIXTURE_ACTIONS = {
    "bist-errors": "$inject-bist-errors",
    "calibration-flag": "$raise-calibration",
    "inject-events": "$inject-events",
    "inject-wake": "$inject-wake",
}
DECLARATION_FIELDS = {"case", "board", "authorization", "mode", "polling", "peer", "peer_profile", "cable",
                      "power_record", "previous_boot", "intervention_timeout_ms", "reinitialize"}
P22_DIAGNOSTIC_CASES = {
    "mse", "tuning-swing", "tuning-mse", "repeater-leader", "repeater-follower", "loopback-mii", "loopback-mii-line",
    "loopback-pcs-in", "loopback-pcs-out", "loopback-digital", "loopback-analog", "loopback-external", "loopback-reverse",
    "bist-both", "bist-analog", "cable-manual", "cable-autorun", "cable-alcd", "compliance-tx100", "compliance-nlp10",
    "compliance-prbs10", "compliance-pattern10", "compliance-cable-break",
}
P22_CLOCK_CASES = {"interface-mii", "interface-rgmii", "interface-rmii25", "interface-rmii50"}
P22_CONTROL_CASES = {"pins", "power-ieee", "power-sleep", "power-passive", "power-deep", "sfd", "wol-pattern", "eee", "lpi"}
P22_OPTICAL_CASES = {"wol-pattern"}
P22_PROFILES = {"clock_profile": P22_CLOCK_CASES, "diagnostic_profile": P22_DIAGNOSTIC_CASES,
                "control_profile": P22_CONTROL_CASES}




@cache
def feature_modules():
    """Load procedure families after the shared campaign primitives are defined."""
    if __package__:
        from . import dp8382x_hil_controls as controls, dp8382x_hil_diagnostics as diagnostics
    else:
        import dp8382x_hil_controls as controls
        import dp8382x_hil_diagnostics as diagnostics
    return {name: (group, module) for group, module in (("diagnostics", diagnostics), ("controls", controls))
            for name in module.CASES}


@cache
def all_cases():
    """Return the observation and feature cases accepted by live and replay entry points."""
    return {**CASES, **{
        name: Case(name, group, module.CASES[name][0], feature_mutation=module.CASES[name][1])
        for name, (group, module) in feature_modules().items()
    }}


def validate_declaration(values):
    """Check admission inputs before I/O and again during evidence replay."""
    if type(values) is not dict or not DECLARATION_FIELDS <= values.keys():
        raise ProtocolError("incomplete campaign fixture declaration")
    profiles = values.keys() - DECLARATION_FIELDS
    if (len(profiles) > 1 or type(values["case"]) is not str or values["case"] not in all_cases() or
            any(name not in P22_PROFILES or values[name] != "dp83822" or values["case"] not in P22_PROFILES[name]
                for name in profiles) or
            values["mode"] not in ("basic", "enhanced", "none") or values["polling"] not in ("exclusive", "concurrent") or
            not all(fixture_identifier(values[key]) for key in ("board", "authorization")) or
            any(values[key] != "" and not fixture_identifier(values[key])
                for key in ("peer", "peer_profile", "cable", "power_record")) or
            type(values["intervention_timeout_ms"]) is not int or
            not 1 <= values["intervention_timeout_ms"] <= 20_000 or type(values["reinitialize"]) is not bool or
            (values["previous_boot"] is not None and
             (type(values["previous_boot"]) is not int or not 0 <= values["previous_boot"] <= U32_MAX))):
        raise ProtocolError("invalid campaign fixture declaration")
    return all_cases()[values["case"]]


@dataclass(frozen=True)
class Intervention:
    action: str
    cleanup: bool


def validate_intervention(row, declaration):
    """Validate bounded declarations before binding them to a particular request."""
    if (type(row) is not dict or row.keys() != {
            "action", "source", "outcome", "after_req", "boot", "elapsed_ms", "budget_ms", "cleanup"} or
            row["action"] not in (*RECOVERY_ACTIONS, *RECOVERY_ACTIONS.values(), *FIXTURE_ACTIONS) or
            row["source"] not in ("operator", "compiled-fixture") or
            (row["action"] in FIXTURE_ACTIONS and row["source"] != "compiled-fixture") or
            row["outcome"] not in ("acknowledged", "declined", "timed_out", "failed") or
            type(row["cleanup"]) is not bool or
            any(type(row[key]) is not int for key in ("after_req", "boot", "elapsed_ms", "budget_ms")) or
            not 1 <= row["after_req"] <= U64_MAX or not 0 <= row["boot"] <= U32_MAX or
            not 0 <= row["elapsed_ms"] <= row["budget_ms"] <= declaration["intervention_timeout_ms"] or
            (row["outcome"] == "timed_out") != (row["elapsed_ms"] == row["budget_ms"])):
        raise ProtocolError("invalid campaign intervention receipt")


def payload(record):
    """Return command fields without the common record envelope."""
    return {key: value for key, value in record.fields.items() if key not in COMMON_FIELDS}


def exact_fields(fields, checks):
    """Require every supplied field once and validate each value."""
    if fields.keys() != checks.keys():
        raise ProtocolError("missing or unexpected command fields")
    for name, allowed in checks.items():
        value = fields[name]
        if isinstance(allowed[0], int):
            integer(value, *allowed)
        elif value not in allowed:
            raise ProtocolError(f"invalid {name}: {value}")


def clean(record):
    """Check a successful command with no independent cleanup failure."""
    return (record.primary, record.fields["detail"], record.fields["cleanup"],
            record.fields["reason"]) == ("OK", "0", "none", "none")


class AssertionFailed(Exception):
    """A correlated command or intervention supplied a nonpassing result."""

    def __init__(self, message, record=None, verdict="FAIL"):
        super().__init__(message)
        self.record = record
        self.verdict = verdict


def require(condition, record, message, verdict="FAIL"):
    if not condition:
        raise AssertionFailed(message, record, verdict)


def feature_fields(record, checks, verdict="FAIL"):
    """Check the payload of an already correlated reply without losing its cleanup route."""
    try:
        exact_fields(payload(record), checks)
    except ProtocolError as error:
        raise AssertionFailed(f"{record.cmd} {error}", record, verdict) from error


def matches(fields, **expected):
    return all(fields.get(key) == str(value) for key, value in expected.items())


def dp83825_role_matches(fields, role):
    """Require current SOR1 and RCSR evidence for the declared RMII clock role."""
    follower = role == "follower"
    return (matches(fields, sor1_valid=1, rcsr_valid=1, straps_stale=0) and
            bool(int(fields["sor1"]) & 8) == bool(int(fields["rcsr"]) & 128) == follower)


def link_changed(record):
    """Recognize the native owner's exact inconsistent-sample terminal."""
    return matches(record.fields, primary="BUSY", detail=OBSERVATION_CHANGED, cleanup="none", reason="none")


def bits(names):
    return dict.fromkeys(names.split(), BIT)


CONFIG = {"valid": BIT, "stale": BIT, "trust": TRUST, "mode": ("unknown", "an", "forced"),
          "modes": (0, 15), "speed_mbps": SPEED, "duplex": DUPLEX, "pause_sym": BIT, "pause_asym": BIT,
          "pair": ("unknown", "auto", "mdi", "mdix"), "flags": (0, 7)}
DEVICE = {**bits("id1_valid id2_valid decoded_valid stale"), "id1": WORD, "id2": WORD, "oui": (0, 2**22-1),
          "model": (0, 63), "revision": (0, 15), "mode": ("basic", "enhanced", "unknown"),
          "identity_state": ("accepted", "rejected", "unassessed"),
          "identity_status": tuple(TERMINAL_STATUS), "identity_detail": I32}
LINK = {**bits("valid stale up resolved pause_valid pause_rx pause_tx observed_valid advertised_valid partner_valid"),
        "observation": ("up", "down", "pending", "wrong_policy", "unresolved"),
        "speed_mbps": SPEED, "duplex": DUPLEX, "negotiation": NEGOTIATION, "observed_us": (0, U64_MAX),
        "policy_mask": (0, 15), "advertised_modes": (0, 15), "partner_modes": (0, 15),
        **dict.fromkeys("bmsr_first bmsr_current anar anlpar aner".split(), WORD),
        "last_status": ("OK",), "last_detail": (0, 0), "round": (0, 0)}


class Campaign:
    """Advance one bounded case only after its typed evidence is available."""

    def __init__(self, declaration, expected):
        self.spec = validate_declaration(declaration)
        self.mirror_bits = {"normal": 0, "mirrored": MIRROR_MASK}.get(expected.get("port_mirror"))
        self.mirror_lost = False
        if self.mirror_bits is not None and self.spec.target:
            # Keep the shared case and saved entry intact. All apply, readback
            # and interrupted-restore paths consume the same effective target.
            target = self.spec.target
            flags = (target.flags & ~SWAP_FLAGS) | (2 if self.mirror_bits else 0)
            self.spec = replace(self.spec, target=replace(target, flags=flags))
        self.feature = feature_modules().get(self.spec.id, (None, None))[1]
        self.baseline = getattr(self.feature, "BASELINES", {}).get(self.spec.id, ())
        self.declaration = declaration
        self.expected = expected
        self.backend = expected["backend"]
        if "port_mirror" not in expected:
            # Old recordings retain their original wire identities. Serial
            # admission now requires an explicit copper routing declaration.
            self.backend = {"p4-netlist-basic": BASIC, "P4-raw-frame": OWNER}.get(self.backend, self.backend)
        self.p22 = expected["variant"] in DP83822
        self.fx = expected.get("medium") == "fiber"
        self.p22_profile = next((name for name in P22_PROFILES if name in declaration), None)
        if self.p22_profile and not self.p22:
            raise ProtocolError("DP83822 profile requires an exact-part declaration")
        self.p25 = expected["variant"] == "DP83825I"
        if self.p25 and self.spec.id not in getattr(self.feature, "P25_CASES", ()):
            self.baseline = ()
        if (declaration["mode"] == "none") != (self.p25 or self.p22):
            raise ProtocolError("operating mode disagrees with declared register map")
        self.a_feature = self.feature is not None and expected["variant"] in ("DP83826AI", "DP83826AE")
        if self.p25 and self.spec.id == "power-deep":
            self.spec = replace(self.spec, feature_mutation=True)
        self.part_control = None
        if self.a_feature and self.spec.group == "controls":
            self.part_control = self.feature.a_control(self.spec.id, declaration["mode"])
        elif self.p25 and self.spec.group == "controls" and self.spec.id in self.feature.P25_CASES:
            self.part_control = self.feature.p25_control(self.spec.id, expected["rmii_role"])
        elif self.p22 and "control_profile" in declaration:
            self.part_control = self.feature.p22_optional_control(self.spec.id)
        elif self.p22 and ("clock_profile" in declaration or
                           ("diagnostic_profile" in declaration and
                            self.spec.id in ("tuning-swing", "tuning-mse", "repeater-leader", "repeater-follower"))):
            self.part_control = self.feature.p22_control(self.spec.id)
        elif self.p22:
            self.baseline = ()
        if self.spec.id == "quality" and not self.p22:
            self.part_control = self.feature.quality_control(self.part_control, self.mirror_bits)
        if self.part_control:
            self.baseline = (self.part_control.baseline.command,)
        self.primary_record = None
        self.interventions = []
        self.last = None
        self.session = None
        self.restoration = "NOT RUN"
        self.failed = None
        self.cleanup_failure = ""
        self.success = False
        self.may_change = False
        self.peer_may_change = False
        self.last_observed = 0
        self.active = self.execute()
        self.next = next(self.active)

    def feature_gate(self):
        """Return the prerequisite that prevents the selected feature from running."""
        # Historical DP83822 feature sessions reported a source gate directly
        # after the handshake. Replay those receipts under their original plan.
        if self.p22 and not self.p22_profile:
            return "DP83822 feature campaign needs its exact-part baseline and verifier"
        if self.spec.id in getattr(self.feature, "P22_ONLY", ()) and not self.p22:
            return "case requires a declared DP83822"
        if self.fx and self.spec.id != "loopback-reverse" and self.spec.id not in P22_OPTICAL_CASES:
            return "case requires a copper fixture"
        if self.p22_profile == "control_profile":
            if self.spec.id == "power-deep":
                return "DP83822 deep-power exit and independent management recovery are source-gated"
            if self.spec.id in ("sfd", "pins", "lpi") and self.expected["interface"] != "MII":
                return "this DP83822 wiring profile requires declared MII pads"
            if self.spec.id in ("sfd", "pins", "lpi") and not self.declaration["cable"]:
                return "declare the simulated pad wiring with --cable before assigning outputs"
            if self.spec.id == "wol-pattern" and not (self.declaration["peer"] and self.declaration["cable"]):
                return "DP83822 wake filter requires an identified simulated indication source and path"
            if self.spec.id.startswith("power-") and not self.declaration["power_record"]:
                return "DP83822 power transition requires the declared independent clock and recovery record"
            if self.spec.id in ("eee", "lpi") and not (self.declaration["peer"] and self.declaration["cable"]
                                                       and self.declaration["peer_profile"] == "an-100-full"):
                return "DP83822 EEE requires a declared 100/full AN peer and cable"
        if self.spec.id == "interface-rgmii" and (not self.p22 or self.expected["interface"] != "RGMII"):
            return "case requires the DP83822 RGMII fixture"
        if self.p22 and self.spec.id in ("interface-rmii25", "interface-rmii50", "repeater-leader", "repeater-follower"):
            role = "leader" if self.spec.id in ("interface-rmii25", "repeater-leader") else "follower"
            if self.expected.get("rmii_role") != role:
                return f"DP83822 clock campaign requires the declared RMII {role} role"
        if self.p25 and self.spec.id not in getattr(self.feature, "P25_CASES", ()):
            return "No DP83825I campaign baseline and verifier for this procedure"
        if (self.expected["target"], self.backend) != ("host", "sim-mdio"):
            return "qualified native feature grant and independent measurement route unavailable"
        rmii_supported = (self.p25 and self.spec.id in ("collision-10", "collision-100", "quality")) or (self.p22 and self.spec.id == "mse")
        if self.spec.id in getattr(self.feature, "MII_CASES", ()) and self.expected["interface"] != "MII" and not rmii_supported:
            return "case requires the MII fixture"
        if not (self.p22 and self.spec.id == "pins") and self.spec.id in getattr(self.feature, "RMII_CASES", ()) and self.expected["interface"] != "RMII":
            return "case requires the RMII fixture"
        mode = getattr(self.feature, "MODES", {}).get(self.spec.id, self.declaration["mode"])
        if not (self.p25 or self.p22) and self.declaration["mode"] != mode:
            return f"case requires {mode} operating mode"
        return None

    def advance(self, value):
        if isinstance(value, dict):
            step = self.next
            validate_intervention(value, self.declaration)
            if (not isinstance(step, Intervention) or len(self.interventions) >= MAX_INTERVENTIONS or
                    (value["action"], value["cleanup"], value["after_req"], value["boot"]) !=
                    (step.action, step.cleanup, self.last.req, self.last.boot) or
                    (value["source"] == "compiled-fixture") != (self.backend == "sim-mdio")):
                raise ProtocolError("intervention does not match the next admitted step")
            self.interventions.append(value)
        else:
            self.last = value
        self.next = self.active.send(value)

    def receipt(self):
        return {"declaration": self.declaration, "interventions": self.interventions}

    def cases(self):
        failure = self.failed
        # A guard, a simulated application probe or a cleanup command can be
        # the last reply. None supplies the missing result of a mutation.
        record = self.primary_record if self.feature or self.spec.mutation else self.last
        if failure:
            record = failure.record
        verdict = failure.verdict if failure else "PASS" if self.success else "INCONCLUSIVE"
        executed = record is not None and verdict not in ("NOT RUN", "BLOCKED")
        message = str(failure) if failure else "typed campaign assertions" if self.success else "campaign interrupted"
        if self.cleanup_failure:
            message += ". Cleanup: " + self.cleanup_failure
        elif self.may_change and self.restoration in ("NOT RUN", "INCONCLUSIVE"):
            message += ". Mutation effects are unresolved and restoration was not proved"
        return [{"id": self.spec.id, "executed": executed, "verdict": verdict,
                 "primary": {"code": record.primary, "detail": int(record.fields["detail"])} if executed else None,
                 "restoration": {"required": self.spec.mutation or self.spec.fault in RECOVERY_ACTIONS,
                                 "verdict": self.restoration}, "message": message}]

    def command(self, text, form="terminal", cleanup=False, delay=0):
        row = yield Command(text, form, cleanup, delay)
        if self.feature and not self.spec.mutation and not cleanup and clean(row):
            self.primary_record = row
        return row

    def mutate(self, text, form="operation"):
        """A new stimulus needs its own terminal reply and restoration proof."""
        self.may_change = True
        self.primary_record = None
        if self.restoration == "PASS":
            self.restoration = "NOT RUN"
        row = yield from self.command(text, form)
        self.primary_record = row
        return row

    def read(self, text, checks=None, form="terminal", cleanup=False, delay=0):
        row = yield from self.command(text, form, cleanup, delay)
        require(clean(row), row, f"{text} did not complete cleanly")
        if checks is not None:
            exact_fields(payload(row), checks)
        return row

    def ready_health(self, cleanup=False):
        row = yield from self.read("cached health", cleanup=cleanup)
        fields = row.fields
        require(matches(fields, health="READY", initialized=1, consecutive=0, last_ok_valid=1) and
                0 < int(fields["successes"]) < U32_MAX and int(fields["failures"]) < U32_MAX and
                0 < int(fields["last_ok_us"]) <= int(fields["time_us"]) + 1 and
                (fields["last_error_valid"] == "0" or
                 0 < int(fields["last_error_us"]) <= int(fields["last_ok_us"])),
                row, "initialized healthy management evidence required")
        return row

    def slot(self, cleanup=False):
        row = yield from self.read("cached operation", cleanup=cleanup)
        require(matches(row.fields, slot="idle", token=0, slot_status="RESULT_NOT_AVAILABLE", slot_detail=0,
                        temporary=0, slot_deadline_us=0), row, "a clean idle slot is required")
        return row

    def transport(self, cleanup=False):
        row = yield from self.read("cached transport", cleanup=cleanup)
        fields = row.fields
        require(matches(fields, stopped=0, clock_invalid=0, controller_reusable=1) and
                0 < int(fields["batches"]) <= int(fields["completed"]) <= int(fields["attempted"]) < U32_MAX,
                row, "usable unsaturated management transport required")
        return row

    def application(self, cleanup=False):
        row = yield from self.command("application status", cleanup=cleanup)
        fields = payload(row)
        if self.backend == "sim-mdio":
            require(not fields and matches(row.fields, primary="UNSUPPORTED", detail=0, cleanup="none",
                                           reason="none", deadline_valid=0),
                    row, "host fixture must report the unavailable application route")
            return row
        require(clean(row), row, "application state unavailable")
        if self.backend == BASIC:
            address = fields.get("ip")
            try:
                ipaddress.IPv4Address(address)
            except (ValueError, TypeError):
                raise ProtocolError("invalid application IP field") from None
            exact_fields(fields, {**bits("installed traffic maintenance retired shutdown carrier"),
                                  "ip": (address,), "events": (0, U32_MAX)})
            available = matches(fields, installed=1, retired=0, shutdown=0)
            stopped = available and matches(fields, traffic=0, maintenance=1)
        else:
            exact_fields(fields, {**bits("ready restart maintenance txattempted retired"),
                                  "phase": ("unconfigured", "waiting", "ready", "active", "withdrawn", "maintenance"),
                                  **dict.fromkeys("rx rxd tx txd".split(), (0, U32_MAX)),
                                  **dict.fromkeys("gen rxexp rxother dma txdenied txbp txdown txfailed".split(),
                                                  (0, U64_MAX)), "txfirst": I32, "txsdk": I32})
            available = fields["retired"] == "0" and fields["phase"] not in ("unconfigured", "withdrawn")
            stopped = available and matches(fields, phase="maintenance", maintenance=1)
        running_boot = self.spec.id == "cold-boot" and self.declaration["polling"] == "concurrent"
        require(stopped or (available and running_boot), row,
                "application stop/fence and maintenance must be proved", "BLOCKED")
        return row

    def check_device(self, row):
        basic = self.declaration["mode"] == "basic"
        id2 = PHY_ID2[self.expected["variant"]][0 if basic or self.p25 or self.p22 else 1]
        require(matches(row.fields, id1_valid=1, id1=0x2000, id2_valid=1, id2=id2,
                        decoded_valid=1, oui=524328, model=(id2 >> 4) & 63, revision=id2 & 0xF,
                        mode="unknown" if self.p25 or self.p22 else self.declaration["mode"], identity_state="accepted", stale=0,
                        identity_status="OK", identity_detail=0), row,
                f"declared {self.expected['variant']} identity is not current")

    def check_role(self, row):
        require(dp83825_role_matches(row.fields, self.expected["rmii_role"]),
                row, "SOR1 and RCSR must both confirm the declared RMII role")

    def entry(self):
        first = yield from self.transport()
        self.entry_req = first.req
        local = yield from self.read("local board")
        require(identity(local, self.expected) == identity(self.session, self.expected), local,
                "local board and session identity disagree")
        caps = yield from self.read("capabilities")
        require(matches(caps.fields, valid=1, modes=12 if self.fx else 15, interfaces=7 if self.p22 else 2 if self.p25 else 3, copper=1,
                        fiber=int(self.expected["variant"] in ("DP83822IF", "DP83822HF")), gigabit=0), caps,
                "current exact-part capability evidence required")
        if self.fx:
            require(matches(caps.fields, copper_modes=15, fiber_modes=12), caps, "per-medium mode masks missing")
        identity_fields = DEVICE
        if self.p25:
            identity_fields = {**DEVICE, **bits("sor1_valid rcsr_valid straps_stale"), "sor1": WORD, "rcsr": WORD}
        device = yield from self.read("connection identity", identity_fields)
        if self.p25:
            self.check_role(device)
        self.check_device(device)
        health = yield from self.ready_health()
        slot = yield from self.slot()
        require(slot.fields["cleanup_owed"] == "0", slot, "pre-existing cleanup debt", "BLOCKED")
        settings = yield from self.read("cached settings")
        link = yield from self.read("cached link")
        app = yield from self.application()
        after = yield from self.transport()
        if self.declaration["polling"] == "exclusive":
            require(payload(first) == payload(after), after, "cached snapshot group changed whole-bus counters")
        return (after, local, caps, device, health, slot, settings, link, app)

    def optical_entry(self):
        """Require a current FX board, a recoverable profile and untracked link observations."""
        medium = yield from self.read("fiber medium", {**bits("valid stale"), "cr2": WORD})
        require(matches(medium.fields, valid=1, stale=0) and int(medium.fields["cr2"]) & 0x4000,
                medium, "live CR2 must independently select 100BASE-FX")
        straps = yield from self.read("fiber straps", {**bits("valid sor1_valid sor2_valid stale boot_fx sd_strap"),
                                                      "sor1": WORD, "sor2": WORD})
        sor1, sor2 = int(straps.fields["sor1"]), int(straps.fields["sor2"])
        board = self.session.fields
        boot = board["boot_medium"]
        require(matches(straps.fields, valid=1, stale=0, sor1_valid=1, sor2_valid=1,
                        boot_fx=int(boot == "fiber"), sd_strap=int(boot == "fiber" and bool(sor1 & 0x0200))) and
                dp83822_straps_match(sor1, sor2, board["interface"], int(board["address"]), board.get("rmii_role"), boot),
                straps, "inconsistent boot medium, SD strap, address or interface")
        desired = yield from self.profile("desired")
        observed = yield from self.profile("observed")
        require(payload(desired) == payload(observed) and
                matches(desired.fields, valid=1, stale=0, trust="VERIFIED", mode="forced", modes=0,
                        speed_mbps=100, pause_sym=0, pause_asym=0, flags=0), observed,
                "verified forced optical profile must be recoverable before maintenance")
        poll = yield from self.read("link read 12", {**LINK, "observation": ("untracked",)})
        require(matches(poll.fields, valid=1, stale=0, up=0, resolved=0, advertised_valid=0, partner_valid=0,
                        pause_valid=0, policy_mask=12), poll, "ordinary optical status must remain untracked")
        return desired, observed

    def fiber_refresh(self):
        """Check explicit restart sampling, preserving the separate restoration verdict."""
        desired, observed = yield from self.optical_entry()
        wait_us = 1000
        result = yield from self.mutate(f"fiber refresh {wait_us}")
        self.may_change = bool(result.op)
        # Freeze the terminal failure before another command can be interrupted.
        try:
            require(clean(result) and result.op and matches(result.fields, core_status="OK", mutation_completed=1,
                    mutation_possible=1, reset_accepted=1, effective_reset="restart", cleanup_owed=0, temporary=0),
                    result, "explicit optical restart failed or was not accepted")
        except AssertionFailed as error:
            self.failed = error
        try:
            # Collect partial samples even after a failed restart. The token
            # distinguishes this operation from an older observation.
            sample = yield from self.read("fiber sample")
            require(matches(sample.fields, sample_token=result.op, first_valid=1, first=0, second_valid=1, second=4,
                            observed_up=1, force_known=1,
                            observed_valid=1) and
                    (not int(desired.fields["fef_owned"]) or sample.fields["force"] == desired.fields["force"]),
                    sample, "refresh lacks correlated complete observation")
            # The compiled owner emits admission before polling the restart. Its
            # observation includes at most one microsecond of simulated clock lag.
            observed_us = int(sample.fields["observed_us"])
            require(result.admitted_at_us is not None and
                    result.admitted_at_us + wait_us <= observed_us <= int(result.fields["time_us"]) + 1 and
                    observed_us < int(result.fields["deadline_us"]),
                    sample, "optical observation time falls outside the refresh interval")
        except AssertionFailed as error:
            if self.failed is None:
                self.failed = error
        if self.may_change:
            yield from self.verify_optical_exit(desired, observed)

    def verify_optical_exit(self, desired, observed):
        self.restoration = "INCONCLUSIVE"
        try:
            yield from self.config("configuration verify", False, True)
            after = yield from self.profile("observed", True)
            require(payload(observed) == payload(after), after, "optical profile changed across maintenance")
            after = yield from self.profile("desired", True)
            require(payload(desired) == payload(after), after, "optical ownership changed across maintenance")
            require((yield from self.slot(True)).fields["cleanup_owed"] == "0", self.last, "cleanup debt remains")
            yield from self.ready_health(True)
        except AssertionFailed as error:
            self.cleanup_failure = str(error)
            self.restoration = error.verdict
        else:
            self.restoration = "PASS"

    def passive(self, before):
        rejection = yield from self.command("registers write c22 24 65536")
        require(not payload(rejection) and matches(rejection.fields, primary="INVALID_PARAM", detail=0, reason="range",
                                                   cleanup="none", deadline_valid=0),
                rejection, "exact local write range rejection required")
        after = yield from self.entry()
        require(all(payload(left) == payload(right) for left, right in zip(before, after)), rejection,
                "rejection changed cached owner, transport, application or PHY evidence")

    def profile(self, scope, cleanup=False):
        schema = {**CONFIG, "flags": (0, 4095)} if self.p22 else CONFIG
        if self.fx:
            schema = {**schema, **bits("sd_owned sd_low fef_owned force disable_gen disable_detect drive_owned"),
                      "drive_code": (0, 15)}
        return (yield from self.read("configuration " + scope, schema, cleanup=cleanup))

    def profiles(self, cleanup=False, unavailable="FAIL"):
        desired = yield from self.profile("desired", cleanup)
        observed = yield from self.profile("observed", cleanup)
        candidate = Profile.read(desired.fields)
        expected_readback = candidate
        if self.p22:
            # Peer attestation lives with intent. Robust/fast MDIX also sets CR2[6].
            flags = candidate.flags & ~2048
            if flags & (1 | 64):
                flags |= 1024
            expected_readback = replace(candidate, flags=flags)
        require(all(matches(row.fields, valid=1, stale=0, trust="VERIFIED") for row in (desired, observed)) and
                expected_readback == Profile.read(observed.fields) and
                candidate.replayable(robust_optional=self.p25 or self.p22, p22=self.p22), observed,
                "complete, equal and VERIFIED desired and observed profiles required", unavailable)
        if self.mirror_bits is not None:
            require(candidate.flags & SWAP_FLAGS == (2 if self.mirror_bits else 0), observed,
                    "profile swaps disagree with the fixture port mirror", unavailable)
        return candidate

    def config(self, text, changed, cleanup=False):
        if changed and not cleanup:
            row = yield from self.mutate(text)
            self.may_change = bool(row.op)
        else:
            row = yield from self.command(text, "operation", cleanup)
        require(clean(row), row, f"{text} did not complete cleanly")
        fields = row.fields
        require(matches(fields, core_status="OK", core_detail=0, sdk_error=0, mutation_completed=int(changed),
                        mutation_possible=int(changed), cleanup_owed=0, temporary=0, an_complete=0,
                        np_requested=0, np_complete=0,
                        np_owed=0, np_refused=0, np_base_event=0, np_base_valid=0, np_base=0, np_missing=0,
                        np_tx=0, np_rx=0, np_duplicates=0, np_words="none"),
                row, f"{text} lacks a complete effect and next-page receipt")

    def guard_feature_cleanup(self):
        """Recheck the stopped owner, usable bus and available operation slot before cleanup."""
        yield from self.application(True)
        yield from self.transport(True)
        row = yield from self.read("cached operation", cleanup=True)
        require(matches(row.fields, slot="idle", token=0, slot_status="RESULT_NOT_AVAILABLE",
                        slot_detail=0, slot_deadline_us=0), row, "cleanup route has an occupied slot")
        return row

    def prove_feature_exit(self, saved, entry_link):
        """Verify the saved profile, ordinary link state and released ownership after restoration."""
        # A failed feature restore cannot be repaired by verifying only the link settings.
        yield from self.config("configuration verify", False, True)
        require((yield from self.profiles(True)) == saved, self.last, "entry link profile was not restored")
        row = yield from self.link(saved, saved.modes, cleanup=True)
        keys = ("observation", "up", "resolved", "speed_mbps", "duplex", "negotiation",
                "partner_valid", "partner_modes", "pause_valid", "pause_rx", "pause_tx")
        require(matches(row.fields, **{key: entry_link.fields[key] for key in keys}), row,
                "ordinary link state differs from the entry observation")
        require((yield from self.slot(True)).fields["cleanup_owed"] == "0", self.last, "cleanup debt remains")
        yield from self.application(True)
        yield from self.transport(True)
        yield from self.ready_health(True)

    def run_feature(self, saved):
        """Keep the feature's primary result separate from independent exit proof."""
        entry_link = yield from self.link(saved, saved.modes)
        yield from self.feature.run(self, saved)
        if self.restoration == "PASS":
            self.restoration = "INCONCLUSIVE"
            try:
                yield from self.prove_feature_exit(saved, entry_link)
            except AssertionFailed as error:
                self.restoration = error.verdict
                self.cleanup_failure = str(error)
            else:
                self.restoration = "PASS"

    def reset(self, kind, cleanup=False):
        command = {"pcs": "recovery reset pcs", "hard": "recovery reset hard", "restart": "recovery restart",
                   "none": "connection initialize none"}[kind]
        if cleanup:
            row = yield from self.command(command, "operation", True)
        else:
            row = yield from self.mutate(command)
            self.may_change = bool(row.op)
        require(clean(row), row, f"{command} did not complete cleanly")
        reset = int(kind != "none")
        require(matches(row.fields, core_status="OK", core_detail=0, requested_reset=kind, effective_reset=kind,
                        reset_required=reset, reset_accepted=reset, reset_complete=reset, persistent_restored=1,
                        mutation_completed=1, mutation_possible=1, cleanup_owed=0, temporary=0, clock_invalid=0,
                        link_valid=0, sor1_valid=1, sor2_valid=0 if self.p25 else 1, straps_stale=0),
                row, f"{kind} reset/replay evidence incomplete")
        if self.p25:
            self.check_role(row)
        elif self.p22:
            require(dp83822_straps_match(int(row.fields["sor1"]), int(row.fields["sor2"]),
                                        self.expected["interface"], self.expected["address"],
                                        self.session.fields.get("rmii_role"), self.session.fields.get("boot_medium", "copper")),
                    row, "latched straps disagree with the declared boot medium, interface or RMII clock role")

    def vod(self):
        row = yield from self.read("registers read mmd 31 0x030E")
        require(matches(row.fields, address=0x030E, devad=31, value=0x4A40), row,
                "10BASE-Te VOD initialization readback must be DEVAD 31 offset 0x030E value 0x4A40")

    def link(self, profile, policy, *, cleanup=False, delay=0, partner=False, retry_changed=False):
        verb = "link partner" if partner else "link read"
        previous = int(self.last.fields["time_us"])
        row = yield from self.command(f"{verb} {policy}", cleanup=cleanup, delay=delay)
        f = row.fields
        if retry_changed and link_changed(row):
            exact_fields(payload(row), {
                **LINK, "observation": ("unavailable",), "last_status": ("BUSY",),
                "last_detail": (OBSERVATION_CHANGED, OBSERVATION_CHANGED),
            })
            require(matches(f, valid=0, stale=1, up=0, resolved=0, speed_mbps=0, duplex="unknown",
                            negotiation="unknown", pause_valid=0, pause_rx=0, pause_tx=0,
                            observed_valid=0, observed_us=0, policy_mask=policy, advertised_valid=0,
                            advertised_modes=0, partner_valid=0, partner_modes=0, bmsr_first=0,
                            bmsr_current=0, anar=0, anlpar=0, aner=0),
                    row, "inconsistent link sample supplied usable evidence")
            return row
        require(clean(row), row, f"{verb} {policy} did not complete cleanly")
        exact_fields(payload(row), LINK if self.mirror_bits is None else {**LINK, "cr3": WORD})
        at = int(f["observed_us"])
        current = int(f["bmsr_current"])
        envelope_time = int(f["time_us"])
        require(matches(f, valid=1, stale=0, observed_valid=1, policy_mask=policy) and
                max(previous, self.last_observed) < at <= envelope_time + 1 and at < int(f["deadline_us"]) and
                bool(current & 4) == (f["up"] == "1") and
                (f["resolved"] == "1" or matches(f, speed_mbps=0, duplex="unknown")) and
                (f["pause_valid"] == "1" or matches(f, pause_rx=0, pause_tx=0)), row, "live link is stale or incoherent")
        self.last_observed = at
        if self.mirror_bits is not None and int(f["cr3"]) & MIRROR_MASK != self.mirror_bits:
            self.mirror_lost = True
            raise AssertionFailed("live CR3 pair or polarity swap disagrees with the fixture", row)
        if profile.mode == "an":
            local = int(f["anar"])
            # SNLS638C table 7-7 requires the local remote-fault bit to be zero.
            local_mask = 0x2DFF if self.p25 or self.p22 else 0x0DFF
            remote_fault = 0x2000 if self.p22 and profile.flags & 32 else 0
            complete = bool(current & 32)
            require(matches(f, advertised_valid=1, advertised_modes=profile.modes,
                            negotiation="complete" if complete else "in_progress") and
                    (local & local_mask) == (1 | profile.modes << 5 | profile.pause_sym << 10 | profile.pause_asym << 11 | remote_fault),
                    row, "local advertisement or AN state differs from readback")
        else:
            require(matches(f, negotiation="disabled", advertised_valid=0, advertised_modes=0, partner_valid=0,
                            partner_modes=0, pause_valid=0, pause_rx=0, pause_tx=0),
                    row, "forced link exposes unqualified AN evidence")
        return row

    def link_down(self, row, profile, pending=False, allow_completed=False):
        f = row.fields
        mode = ("down", "pending") if pending else ("down",)
        negotiation = ("disabled",) if profile.mode == "forced" else ("in_progress",)
        if allow_completed and profile.mode == "an" and f["observation"] == "down":
            negotiation += ("complete",)
        require(f["observation"] in mode and matches(f, resolved=0, partner_valid=0, partner_modes=0,
                                                     pause_valid=0, pause_rx=0, pause_tx=0,
                                                     up=int(f["observation"] == "pending")) and f["negotiation"] in negotiation,
                row, "down or pending link must withhold resolved mode, partner ability and pause")

    def link_up(self, row, profile, wrong=False):
        f = row.fields
        spec = self.spec
        speed, duplex = TECHNOLOGIES[spec.resolved]
        require(matches(f, observation="wrong_policy" if wrong else "up", up=1, resolved=1,
                        speed_mbps=speed, duplex=duplex) and bool(int(f["policy_mask"]) & spec.resolved) != wrong,
                row, "resolved speed/duplex and policy evidence disagree")
        if profile.mode == "forced":
            return
        peer = int(f["anlpar"])
        expected_word = 1 | spec.partner_modes << 5 | spec.partner_pause << 10
        common = profile.modes & spec.partner_modes
        require(matches(f, negotiation="complete", partner_valid=1, partner_modes=spec.partner_modes) and
                int(f["aner"]) & 0x11 == 1 and (peer & 0x0DFF) == expected_word and
                bool(common) and (1 << (common.bit_length() - 1)) == spec.resolved,
                row, "qualified partner ability does not account for the resolved mode")
        asym = bool(profile.pause_asym and spec.partner_pause & 2)
        sym = bool(profile.pause_sym and spec.partner_pause & 1)
        rx, tx = sym or (asym and profile.pause_sym), sym or (asym and spec.partner_pause & 1)
        require(matches(f, pause_valid=int(duplex == "full"), pause_rx=int(bool(rx)), pause_tx=int(bool(tx))),
                row, "directional pause evidence differs from qualified base pages")

    def intervene(self, action, cleanup=False):
        # The physical effect may have happened even if acknowledgment is lost.
        previous = self.peer_may_change
        self.peer_may_change = True
        try:
            receipt = yield Intervention(action, cleanup)
        except AssertionFailed:
            # The host stopped at a clean boundary before offering this action.
            self.peer_may_change = previous
            raise
        require(receipt["outcome"] == "acknowledged", self.last, f"{action}: {receipt['outcome']}", "INCONCLUSIVE")

    def wait_link(self, profile, policy, wanted, *, cleanup=False, partner=False):
        # Include rejected, inconsistent bookends in the observation window.
        # Operator acknowledgment and host exchange each have separate bounds.
        anchor = None
        for index in range(8):
            if cleanup and self.mirror_bits is not None:
                # Count the nonce and this iteration's contiguous requests.
                # Reserve 10 for guarded apply and exit, one health probe and,
                # if granted, a failed apply, three new guards, desired and init.
                used = self.last.req - self.entry_req + 2
                reserve = 17 if self.declaration["reinitialize"] else 11
                require(used + reserve < MAX_COMMANDS, self.last,
                        "peer recovery stopped to reserve saved-profile restoration", "INCONCLUSIVE")
            row = yield from self.link(profile, policy, cleanup=cleanup, delay=0.25 if index else 0,
                                       partner=partner, retry_changed=True)
            finished = int(row.fields["time_us"])
            if anchor is None:
                anchor = finished
            require(finished - anchor <= 3_000_000, row, "link observation window expired")
            if link_changed(row):
                continue
            observation = row.fields["observation"]
            if observation in ("up", "wrong_policy"):
                self.link_up(row, profile, wrong=wanted == "wrong_policy")
                if observation == wanted:
                    self.peer_may_change = False
                    return
            else:
                self.link_down(row, profile, pending=True, allow_completed=True)
                if observation == wanted:
                    return
        raise AssertionFailed("link did not reach the requested state after eight live observations", row)

    def mode_or_fault(self, profile):
        spec = self.spec
        pre = yield from self.ready_health()
        policy = spec.policy or spec.resolved or profile.modes
        if spec.fault in ("down", "no-common"):
            row = yield from self.link(profile, policy)
            self.link_down(row, profile, pending=spec.fault == "no-common")
        else:
            yield from self.wait_link(profile, policy, "wrong_policy" if spec.fault == "wrong_policy" else "up",
                                      partner=profile.mode == "an" and not spec.fault)
        if spec.fault in RECOVERY_ACTIONS:
            yield from self.intervene(spec.fault)
            yield from self.wait_link(profile, policy, "down")
            yield from self.intervene(RECOVERY_ACTIONS[spec.fault])
            yield from self.wait_link(profile, policy, "up")
        post = yield from self.ready_health()
        require(post.fields["failures"] == pre.fields["failures"] and
                int(post.fields["successes"]) > int(pre.fields["successes"]), post,
                "link evidence must retain successful management and unchanged failures")
        yield from self.application()

    def guard_restore(self):
        """Check stopped ownership, usable transport and the idle slot before replay."""
        yield from self.application(True)
        yield from self.transport(True)
        return (yield from self.slot(True))

    def replay_known_intent(self, saved):
        desired = yield from self.profile("desired", True)
        require(self.declaration["reinitialize"] and matches(desired.fields, valid=1, stale=0) and
                Profile.read(desired.fields) in (saved, self.spec.target), desired,
                "cleanup debt requires an authorized reinitialize of a known current target")
        yield from self.reset("none", True)

    def apply_saved(self, saved, replayed):
        """Allow one guarded recovery if this apply first detects invalidation."""
        try:
            yield from self.config(saved.apply(), True, True)
            return
        except AssertionFailed as error:
            # Only an admitted, pre-write invalidation can take this path.
            row = error.record
            if (replayed or self.mirror_bits is None or not row or not row.op or
                    not matches(row.fields, primary="INVALID_CONFIG", detail=DEVICE_INVALIDATED,
                                core_status="INVALID_CONFIG", core_detail=DEVICE_INVALIDATED,
                                cleanup="none", cleanup_owed=0, temporary=0, sdk_error=0,
                                mutation_completed=0, mutation_possible=0)):
                raise
            if self.failed is None:
                self.failed = error
            else:
                self.cleanup_failure = ". ".join(filter(None, (self.cleanup_failure, str(error))))
                self.restoration = "FAIL"
        require(self.declaration["reinitialize"], row,
                "reinitialization not authorized, saved profile was not restored", "NOT RUN")
        slot = yield from self.guard_restore()
        require(slot.fields["cleanup_owed"] == "0", slot, "new cleanup debt after device invalidation")
        yield from self.replay_known_intent(saved)
        yield from self.config(saved.apply(), True, True)

    def restore(self, saved):
        self.restoration = "INCONCLUSIVE"
        failure = self.failed.record if self.failed else None
        if self.peer_may_change:
            try:
                yield from self.intervene(RECOVERY_ACTIONS[self.spec.fault], True)
                yield from self.wait_link(self.spec.target, 8, "up", cleanup=True)
                failure = None  # The fresh successful read proves initialization.
            except AssertionFailed as error:
                failure = error.record
                self.cleanup_failure = str(error)
                self.restoration = error.verdict
        try:
            slot = yield from self.guard_restore()
            needs_replay = slot.fields["cleanup_owed"] == "1"
            failed_io = (failure and failure.primary != "OK" and not link_changed(failure)
                         and failure.cmd not in ("application.status", "cached.health"))
            failed_vod = self.spec.id == "10base-te" and failure and failure.cmd == "registers.read"
            if not needs_replay and (failed_vod or (self.mirror_bits is not None and (self.mirror_lost or failed_io))):
                # Even a successful raw VOD read can withdraw initialization.
                # As with mirror loss, there may be no slot cleanup obligation.
                health = yield from self.read("cached health", cleanup=True)
                if self.mirror_lost or health.fields["initialized"] == "0":
                    require(self.declaration["reinitialize"], health,
                            "reinitialization not authorized, saved profile was not restored", "NOT RUN")
                    needs_replay = True
            if needs_replay:
                yield from self.replay_known_intent(saved)
            if self.spec.target or self.failed:
                yield from self.apply_saved(saved, needs_replay)
            yield from self.config("configuration verify", False, True)
            require((yield from self.profiles(True)) == saved, self.last, "saved entry profile was not restored")
            require((yield from self.slot(True)).fields["cleanup_owed"] == "0", self.last, "cleanup debt remains")
            yield from self.application(True)
            yield from self.ready_health(True)
            if not self.cleanup_failure:
                self.restoration = "PASS"
            elif self.mirror_bits is not None:
                self.cleanup_failure += ". Saved profile restored and verified"
        except AssertionFailed as error:
            self.cleanup_failure = ". ".join(filter(None, (self.cleanup_failure, str(error))))
            if self.restoration != "FAIL":
                self.restoration = error.verdict

    def execute(self):
        self.session = yield Command("session")
        spec, d = self.spec, self.declaration
        saved = None
        try:
            require(clean(self.session), self.session, "session is not current")
            require(spec.id != "int-pin", None, "wired INT edge evidence unavailable in this campaign", "BLOCKED")
            require(self.backend in ("sim-mdio", BASIC, OWNER), None, "application owner schema unavailable", "BLOCKED")
            require(d["polling"] == "exclusive" or spec.id == "cold-boot", None,
                    "concurrent polling requires command-attributed accounting", "BLOCKED")
            if self.fx:
                require(spec.id in {"observe", "fiber-refresh", "loopback-reverse"} | P22_OPTICAL_CASES, None, "case requires a copper fixture", "BLOCKED")
            if spec.id == "fiber-refresh":
                require(self.fx and self.backend == "sim-mdio", None, "simulated IF/HF optical board required", "BLOCKED")
            if self.feature:
                gate = self.feature_gate()
                require(gate is None, None, gate, "BLOCKED")
            require(not spec.peer or (d["peer_profile"] == spec.peer and
                    (spec.peer == "open" or (d["peer"] and d["cable"]))), None,
                    f"missing compatible fixture declaration for {spec.peer}", "NOT RUN")
            if spec.id == "cold-boot":
                require(d["power_record"] and d["previous_boot"] is not None, None,
                        "missing authorized cold-start record or prior boot identity", "NOT RUN")
                require(self.session.boot != d["previous_boot"] and self.session.req == 1, self.session,
                        "cold-start record requires a distinct boot and first request")
            before = yield from self.entry()
            if spec.id == "fiber-refresh":
                yield from self.fiber_refresh()
            elif self.fx and spec.id in {"loopback-reverse"} | P22_OPTICAL_CASES:
                desired, observed = yield from self.optical_entry()
                yield from self.feature.run(self, None)
                if self.restoration == "PASS":
                    yield from self.verify_optical_exit(desired, observed)
            elif spec.id == "observe":
                yield from self.passive(before)
            elif spec.id == "cold-boot":
                yield from self.profiles(unavailable="BLOCKED")
                if d["polling"] == "exclusive" and not (self.p25 or self.p22):
                    yield from self.vod()
            else:
                saved = yield from self.profiles(unavailable="BLOCKED")
                require(self.backend == "sim-mdio" or not (saved.mode == "forced" and saved.duplex == "half" and
                                                           saved.flags & 4), self.last,
                        "native route cannot restore this extended half-duplex profile", "BLOCKED")
                yield from self.config("configuration verify", False)
                require((yield from self.profiles()) == saved, self.last, "entry profile changed during verification")
                require((yield from self.slot()).fields["cleanup_owed"] == "0", self.last, "cleanup debt bars mutation")
                if self.feature:
                    yield from self.run_feature(saved)
                elif spec.reset:
                    yield from self.reset(spec.reset)
                    if self.mirror_bits is not None:
                        # The reset terminal explicitly invalidates the cached
                        # link. Request a new sample without restricting modes.
                        yield from self.link(saved, 15)
                else:
                    yield from self.config(spec.target.apply(), True)
                    yield from self.config("configuration verify", False)
                    require((yield from self.profiles()) == spec.target, self.last, "target profile readback differs")
                    if spec.resolved or spec.fault:
                        yield from self.mode_or_fault(spec.target)
                    if spec.id == "10base-te" and not (self.p25 or self.p22):
                        yield from self.vod()
            self.success = self.failed is None
        except AssertionFailed as error:
            self.failed = error
        if self.may_change and self.feature is None and spec.id != "fiber-refresh":
            yield from self.restore(saved)
        yield None
