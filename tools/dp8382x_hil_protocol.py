"""Validate schema-1 records and reported firmware and board identity.

The decoder accepts fragmented bytes and limits each machine record to 1024
bytes including its line ending. The caller correlates decoded records with
the session nonce, boot, requests and operations.
"""

from __future__ import annotations

from dataclasses import dataclass
import re


PREFIX = b"@DP8382X "
MAX_RECORD_BYTES = 1024
U32_MAX = (1 << 32) - 1
U64_MAX = (1 << 64) - 1
I32_MIN = -(1 << 31)
I32_MAX = (1 << 31) - 1

COMMON_FIELDS = frozenset("schema boot req type cmd op state primary detail cleanup cleanup_detail "
                          "time_valid time_us deadline_valid deadline_us reason".split())
STATUS_NAMES = frozenset("OK IN_PROGRESS INVALID_PARAM INVALID_CONFIG NOT_BOUND NOT_INITIALIZED UNSUPPORTED "
                         "DEVICE_NOT_FOUND DEVICE_MISMATCH MDIO_ERROR MDIO_TIMEOUT OPERATION_TIMEOUT "
                         "CONFIG_MISMATCH BUSY CANCELLED RESULT_NOT_AVAILABLE TOKEN_MISMATCH".split())
TERMINAL_STATUS = STATUS_NAMES - {"IN_PROGRESS"}
SYNTAX_REASONS = frozenset("empty command topic arity enum number nonce token_count token_length line_length "
                           "byte input_loss profile range space access".split())
_IDENTITY_FIELDS = frozenset("nonce library firmware tree sdk target backend clock variant interface address".split())
_CONSOLE_FIELDS = frozenset({"console", "baud"})
_IDENTITY_REQUIRED = frozenset({"target", "backend", "variant", "interface", "address"})
_IDENTITY_OPTIONAL = frozenset({"firmware", "firmware_prefix", "tree", "sdk", "clock", "console", "baud", "rmii_role", "medium", "boot_medium", "sd_wired", "port_mirror", "board_profile"})
_FIELD = re.compile(rb"([a-z][a-z0-9_]*)=([A-Za-z0-9_.:-]+)")
_COMMAND = re.compile(r"[a-z][a-z0-9-]*(?:\.[a-z][a-z0-9-]*)?", re.ASCII)
_TOKEN = re.compile(r"[A-Za-z0-9_.:-]{1,64}", re.ASCII)
_DECIMAL = re.compile(r"0|-?[1-9][0-9]*", re.ASCII)
_REVISION = re.compile(r"[0-9a-f]{7,64}", re.ASCII)
_PAGES = re.compile(r"(?:[0-9A-F]{4}|----)+", re.ASCII)
_TREES = {"clean", "dirty", "unknown"}
_INTERFACES = {"MII", "RMII", "RGMII"}
_PORT_MIRRORS = {"unspecified", "normal", "mirrored"}
DP83822 = frozenset({"DP83822I", "DP83822H", "DP83822IF", "DP83822HF"})
# SNLS647I and SNLS783A PHYIDR2: BASIC then ENHANCED. AI and AE have
# indistinguishable wire words. The firmware/board declaration binds the grade.
PHY_ID2 = {"DP83826I": (0xA111, 0xA131), "DP83826E": (0xA111, 0xA131),
           "DP83826AI": (0xA114, 0xA134), "DP83826AE": (0xA114, 0xA134),
           "DP83825I": (0xA140,)}  # SNLS638C table 7-6, no BASIC/ENHANCED distinction.
PHY_ID2.update(dict.fromkeys(DP83822, (0xA240,)))
VARIANTS = frozenset(PHY_ID2)


class ProtocolError(ValueError):
    """A stream, payload, or identity cannot supply valid protocol evidence."""


def integer(value: str, lo: int, hi: int) -> int:
    """Read a canonical decimal token in the inclusive range, before arithmetic."""
    if (type(value) is not str or len(value) > max(len(str(lo)), len(str(hi))) or
            _DECIMAL.fullmatch(value) is None):
        raise ProtocolError("malformed decimal integer")
    result = int(value)
    if not lo <= result <= hi:
        raise ProtocolError("decimal integer out of range")
    return result


@dataclass(frozen=True, slots=True)
class Record:
    """A decoded record, with original protocol strings and typed correlation fields."""

    fields: dict[str, str]
    admitted_at_us: int | None = None  # Session metadata from the matching admission record.

    @property
    def boot(self) -> int:
        return integer(self.fields["boot"], 0, U32_MAX)

    @property
    def req(self) -> int:
        return integer(self.fields["req"], 1, U64_MAX)

    @property
    def op(self) -> int:
        return integer(self.fields["op"], 0, U64_MAX)

    @property
    def cmd(self) -> str:
        return self.fields["cmd"]

    @property
    def state(self) -> str:
        return self.fields["state"]

    @property
    def primary(self) -> str:
        return self.fields["primary"]


def _choice(value: str, choices: set[str] | frozenset[str], field: str) -> str:
    if type(value) is not str or value not in choices:
        raise ProtocolError(f"invalid {field}")
    return value


def _token(value: str, field: str) -> str:
    if type(value) is not str or _TOKEN.fullmatch(value) is None:
        raise ProtocolError(f"invalid identity {field} token")
    return value


def _numbers(fields: dict[str, str], names: str, lo: int, hi: int) -> None:
    for name in names.split():
        try:
            integer(fields[name], lo, hi)
        except ProtocolError as error:
            raise ProtocolError(f"{name}: {error}") from error


def _timestamp(fields: dict[str, str], flag: str, value: str) -> None:
    _numbers(fields, flag, 0, 1)
    _numbers(fields, value, 0, U64_MAX)
    if fields[flag] == "0" and fields[value] != "0":
        raise ProtocolError(f"{value} present without {flag}")


def _keys(fields: dict[str, str], payload: frozenset[str] = frozenset()) -> None:
    missing = (COMMON_FIELDS | payload) - fields.keys()
    extra = fields.keys() - (COMMON_FIELDS | payload)
    if missing or extra:
        raise ProtocolError(f"wrong fields for {fields.get('cmd', 'record')}: "
                            f"missing={sorted(missing)}, extra={sorted(extra)}")


def dp83822_straps_match(sor1, sor2, interface, address, rmii_role=None, boot_medium="copper"):
    """Check a DP83822 strap pair against its functional boot-medium and interface declaration."""
    # SNLS505H tables 7-10..13 and 8-84/85. Each field encodes pin mode minus one.
    col, rx_er, rx_dv = (sor1 >> 10) & 3, (sor1 >> 8) & 3, (sor1 >> 4) & 3
    address_pins = (col, sor1 >> 12, sor1 >> 14, sor2, sor2 >> 2)
    strapped_address = sum(1 << bit for bit, pin in enumerate(address_pins) if pin & 2)
    if rx_er in (1, 2):
        strapped_interface = "RGMII" if rx_dv in (0, 2) else None
    else:
        strapped_interface = ("MII", None, "RMII", "RMII")[rx_dv]
    if rmii_role is not None and (strapped_interface != "RMII" or
                                  rmii_role != ("follower" if rx_dv == 3 else "leader")):
        return False
    return ((col in (1, 2)) == (boot_medium == "fiber") and (sor1 & 3) in (0, 3) and
            address == strapped_address and interface == strapped_interface)


def _rmii_declaration(fields):
    if "board_profile" in fields:
        profile = _choice(fields["board_profile"], {"p4x", "s31"}, "board profile")
        if fields["target"] != {"p4x": "esp32p4", "s31": "esp32s31"}[profile]:
            raise ProtocolError("board profile disagrees with the target")
    if fields.get("variant") in DP83822:
        medium = fields.get("medium")
        if medium not in ("copper", "fiber"):
            raise ProtocolError("DP83822 requires its declared medium")
        if medium == "fiber" and (fields["variant"] not in ("DP83822IF", "DP83822HF") or fields["interface"] == "RGMII"):
            raise ProtocolError("100BASE-FX requires an IF/HF MII or RMII declaration")
        if "sd_wired" in fields and fields["sd_wired"] not in ("0", "1"):
            raise ProtocolError("SD wiring must be a declared bit")
        if "boot_medium" in fields:
            if (fields["boot_medium"] not in ("copper", "fiber") or
                    (fields["boot_medium"] == "fiber" and fields["variant"] not in ("DP83822IF", "DP83822HF"))):
                raise ProtocolError("invalid optical board declaration")
    elif ("medium" in fields or "boot_medium" in fields or "sd_wired" in fields) or fields.get("interface") == "RGMII":
        raise ProtocolError("unexpected medium or RGMII declaration for this part")
    if fields.get("variant") == "DP83825I":
        if fields.get("interface") != "RMII" or fields.get("rmii_role") not in ("leader", "follower"):
            raise ProtocolError("DP83825I requires RMII and an explicit leader or follower role")
    elif fields.get("variant") in DP83822 and "rmii_role" in fields:
        if fields.get("interface") != "RMII" or fields["rmii_role"] not in ("leader", "follower"):
            raise ProtocolError("DP83822 clock role requires RMII and a leader or follower declaration")
    elif "rmii_role" in fields:
        raise ProtocolError("part has no explicit fixture clock role")
    if "port_mirror" in fields:  # Absent from FX firmware and from recordings made before the declaration.
        _choice(fields["port_mirror"], _PORT_MIRRORS, "port mirror declaration")
        if fields.get("medium") == "fiber":
            raise ProtocolError("port mirror declaration requires copper")


def _wire_identity(fields: dict[str, str]) -> None:
    has_console = bool(fields.keys() & _CONSOLE_FIELDS)
    required = _IDENTITY_FIELDS | _CONSOLE_FIELDS if has_console else _IDENTITY_FIELDS
    if fields.get("variant") == "DP83825I" or (fields.get("variant") in DP83822 and "rmii_role" in fields):
        required = required | {"rmii_role"}
    if fields.get("variant") in DP83822:
        required = required | {"medium"}
        if fields.get("medium") == "fiber" or "boot_medium" in fields:
            required = required | {"boot_medium", "sd_wired"}
    required = required | (fields.keys() & {"port_mirror", "board_profile"})
    _keys(fields, required)
    _rmii_declaration(fields)
    for name in ("nonce", "firmware", "sdk", "target", "backend", "clock"):
        _token(fields[name], name)
    version = fields["library"].split(".")
    if len(version) != 3:
        raise ProtocolError("invalid library version")
    for part in version:
        integer(part, 0, 65535)
    _choice(fields["tree"], _TREES, "firmware tree")
    _choice(fields["variant"], VARIANTS | {"unknown"}, "PHY variant")
    _choice(fields["interface"], _INTERFACES, "MAC interface")
    _numbers(fields, "address", 0, 31)
    if has_console:
        _token(fields["console"], "console")
        _numbers(fields, "baud", 0, U32_MAX)
    if fields["firmware"] == "unknown" and fields["tree"] != "unknown":
        raise ProtocolError("unknown firmware requires unknown tree evidence")
    if fields["cmd"] != "session" and fields["nonce"] != "none":
        raise ProtocolError("nonce outside session handshake")


def validate_expected_identity(expected: dict[str, object]) -> None:
    """Check operator identity expectations before opening a fixture or serial port."""
    if (type(expected) is not dict or not _IDENTITY_REQUIRED.issubset(expected) or
            expected.keys() - (_IDENTITY_REQUIRED | _IDENTITY_OPTIONAL)):
        raise ProtocolError("expected identity requires target, backend, variant, interface and address")
    for name in ("target", "backend"):
        if _token(expected[name], name) == "unknown":
            raise ProtocolError(f"expected {name} must be known")
    _choice(expected["variant"], VARIANTS, "expected PHY variant")
    _choice(expected["interface"], _INTERFACES, "expected MAC interface")
    _rmii_declaration(expected)
    address = expected["address"]
    if type(address) is not int or not 0 <= address <= 31:
        raise ProtocolError("expected address must be an integer in 0..31")
    if "baud" in expected:
        baud = expected["baud"]
        if type(baud) is not int or not 0 <= baud <= U32_MAX:
            raise ProtocolError("expected baud must be a uint32 integer")
    if "tree" in expected:
        _choice(expected["tree"], _TREES, "expected firmware tree")
    for name in ("sdk", "clock", "console"):
        if name in expected:
            _token(expected[name], name)
    firmware, prefix = expected.get("firmware"), expected.get("firmware_prefix")
    if "firmware" in expected and "firmware_prefix" in expected:
        raise ProtocolError("choose an exact firmware revision or a prefix")
    if "firmware" in expected and (type(firmware) is not str or len(firmware) not in (40, 64) or
                                   _REVISION.fullmatch(firmware) is None):
        raise ProtocolError("expected exact firmware must be a 40- or 64-digit lowercase Git revision")
    if "firmware_prefix" in expected and (type(prefix) is not str or _REVISION.fullmatch(prefix) is None):
        raise ProtocolError("expected firmware prefix must contain 7..64 lowercase hex digits")


def observed_identity(record: Record) -> dict[str, object]:
    """Copy the wire identity and mark its firmware revision unverified."""
    fields = record.fields
    if (fields.get("cmd") not in {"session", "version", "local.board"} or
            fields.get("primary") != "OK" or fields.get("state") != "terminal"):
        raise ProtocolError("identity requires a successful identity record")
    _wire_identity(fields)
    keys = fields.keys() - COMMON_FIELDS - {"nonce"}
    observed: dict[str, object] = {key: fields[key] for key in sorted(keys)}
    observed["address"] = integer(fields["address"], 0, 31)
    if "baud" in fields:
        observed["baud"] = integer(fields["baud"], 0, U32_MAX)
    observed["firmware_strength"] = "unverified"
    return observed


def identity(record: Record, expected: dict[str, object]) -> dict[str, object]:
    """Return verified observed identity, with explicit exact, prefix, or unverified strength."""
    validate_expected_identity(expected)
    observed = observed_identity(record)
    for name in ("target", "backend", "variant", "interface", "address", "tree", "sdk", "clock", "console", "baud", "rmii_role", "medium", "boot_medium", "sd_wired", "port_mirror", "board_profile"):
        value = expected.get(name)
        if value is not None and observed.get(name) != value:
            raise ProtocolError(f"firmware identity mismatch: {name}")

    firmware = record.fields["firmware"]
    exact, prefix = expected.get("firmware"), expected.get("firmware_prefix")
    strength = "unverified"
    if exact is not None:
        if firmware != exact:
            raise ProtocolError("firmware identity mismatch: exact revision")
        strength = "exact"
    elif prefix is not None:
        if _REVISION.fullmatch(firmware) is None or not firmware.startswith(prefix):
            raise ProtocolError("firmware identity mismatch: prefix is not proved by the observed revision")
        strength = "prefix"
        observed["firmware_prefix"] = prefix
    observed["firmware_strength"] = strength
    return observed


_HEALTH = frozenset("health initialized successes failures consecutive last_error last_detail last_ok_valid "
                    "last_ok_us last_error_valid last_error_us".split())
_TRANSPORT = frozenset("batches attempted completed stopped clock_invalid controller_reusable".split())
_OPERATION = frozenset("slot token slot_status slot_detail cleanup_owed temporary slot_deadline_us".split())
_CONFIG_RESULT = frozenset("core_status core_detail sdk_error mutation_completed mutation_possible cleanup_owed "
                          "temporary an_complete np_requested np_complete np_owed np_refused np_base_event "
                          "np_base_valid np_base np_missing np_tx np_rx np_duplicates np_words".split())
_LINK = frozenset("valid stale up resolved speed_mbps duplex negotiation pause_valid pause_rx pause_tx "
                   "observed_valid observed_us".split())
_SETTINGS = frozenset("trust desired_valid desired_mode desired_modes desired_speed_mbps desired_duplex "
                       "observed_valid observed_stale observed_mode observed_modes observed_speed_mbps "
                       "observed_duplex".split())
_SETTINGS_SWAPS = frozenset({"observed_pair_swap", "observed_polarity_swap"})  # Both or neither. FX firmware omits them.
_READ = frozenset("address devad value".split())
_CAPS = frozenset("valid modes interfaces copper fiber gigabit".split())
_SIMPLE = {"help": frozenset(), "unknown": frozenset(), "local.color": frozenset({"color"}),
           "local.quiet": frozenset({"quiet"}), "cached.health": _HEALTH, "cached.transport": _TRANSPORT,
           "cached.operation": _OPERATION, "owner.status": _OPERATION, "cached.link": _LINK,
           "cached.settings": _SETTINGS,
           "cached.observation": frozenset("observation_status observation_detail observation_cause stop_required".split()),
           "registers.read": _READ, "capabilities": _CAPS}


def _validate_payload(record: Record) -> None:
    fields, cmd = record.fields, record.cmd
    if fields["deadline_valid"] == "1" and (
            cmd.startswith("cached.") or cmd in ("session", "version", "local.board", "owner.status")):
        raise ProtocolError("passive record carries a command deadline")
    if cmd in ("session", "version", "local.board"):
        if record.state != "terminal" or record.op != 0:
            raise ProtocolError("identity query cannot carry an operation token")
        if record.primary == "OK":
            _wire_identity(fields)
        else:
            _keys(fields)
        return
    if cmd in ("configuration.verify", "configuration.apply"):
        if record.state != "terminal" or record.op == 0:
            _keys(fields)
            return
        _keys(fields, _CONFIG_RESULT)
        _choice(fields["core_status"], TERMINAL_STATUS, "core status")
        _numbers(fields, "core_detail sdk_error", I32_MIN, I32_MAX)
        _numbers(fields, "mutation_completed mutation_possible cleanup_owed temporary an_complete np_requested "
                         "np_complete np_owed np_refused np_base_event np_base_valid np_missing", 0, 1)
        _numbers(fields, "np_base", 0, 65535)
        _numbers(fields, "np_tx", 0, 255)
        _numbers(fields, "np_rx", 0, 16)
        _numbers(fields, "np_duplicates", 0, U32_MAX)
        count = int(fields["np_rx"])
        words = fields["np_words"]
        if (count == 0 and words != "none") or (count != 0 and (len(words) != 4 * count or
                                                               _PAGES.fullmatch(words) is None)):
            raise ProtocolError("next-page words do not match the retained count")
        return
    if cmd == "fiber.sample":
        keys = frozenset("sample_token first_valid first second_valid second force_known force observed_up observed_valid observed_us".split())
        if record.state != "terminal" or record.op or fields["deadline_valid"] != "0":
            raise ProtocolError("cached optical refresh cannot carry a deadline or active token")
        _keys(fields, keys if record.primary == "OK" else frozenset())
        if record.primary == "OK":
            _numbers(fields, "sample_token", 0, U64_MAX)
            _numbers(fields, "first second", 0, 65535)
            _numbers(fields, "first_valid second_valid force_known force observed_up", 0, 1)
            _timestamp(fields, "observed_valid", "observed_us")
            if ((fields["first_valid"] == "0" and (fields["first"] != "0" or fields["second_valid"] == "1")) or
                (fields["second_valid"] == "0" and fields["second"] != "0") or
                (fields["force_known"] == "0" and fields["force"] == "1") or
                (fields["observed_up"] == "1") != bool(int(fields["second"]) & 4)):
                raise ProtocolError("inconsistent retained FX refresh samples")
        return
    if cmd not in _SIMPLE:
        return  # Other command-specific contracts belong to their suite assertions.
    if record.state != "terminal" or record.op != 0:
        raise ProtocolError("terminal local, cached or read command cannot carry an operation token")
    keys = _SIMPLE[cmd]
    if cmd == "capabilities" and ("fiber_modes" in fields or "copper_modes" in fields):
        keys |= {"fiber_modes", "copper_modes"}
    if cmd == "cached.link" and "change_tracked" in fields:
        keys |= {"change_tracked"}
    if cmd == "cached.settings" and fields.keys() & _SETTINGS_SWAPS:
        keys |= _SETTINGS_SWAPS
    _keys(fields, keys if record.primary == "OK" else frozenset())
    if record.primary != "OK":
        return
    if cmd == "cached.health":
        _choice(fields["health"], {"UNINIT", "READY", "DEGRADED", "OFFLINE"}, "health")
        _choice(fields["last_error"], TERMINAL_STATUS, "last health error")
        _numbers(fields, "successes failures consecutive", 0, U32_MAX)
        _numbers(fields, "initialized", 0, 1)
        health = fields["health"]
        initialized = fields["initialized"] == "1"
        if initialized != (health != "UNINIT") or (
                initialized and (health == "READY") != (fields["consecutive"] == "0")):
            raise ProtocolError("transport health conflicts with initialization or failure streak")
        _numbers(fields, "last_detail", I32_MIN, I32_MAX)
        _timestamp(fields, "last_ok_valid", "last_ok_us")
        _timestamp(fields, "last_error_valid", "last_error_us")
    elif cmd == "cached.observation":
        status = _choice(fields["observation_status"], TERMINAL_STATUS, "observation status")
        detail = integer(fields["observation_detail"], I32_MIN, I32_MAX)
        _numbers(fields, "stop_required", 0, 1)
        causes = {1: "board_failed", 2: "agreement_lost", 3: "mode_unresolved", 4: "stop_required"}
        cause = causes.get(detail, "unspecified") if status == "NOT_INITIALIZED" else "none"
        if fields["observation_cause"] != cause or (status == "OK" and detail != 0):
            raise ProtocolError("observation cause or detail conflicts with its status")
    elif cmd == "cached.transport":
        _numbers(fields, "batches attempted completed", 0, U32_MAX)
        _numbers(fields, "stopped clock_invalid controller_reusable", 0, 1)
        if int(fields["completed"]) > int(fields["attempted"]):
            raise ProtocolError("completed MDIO frames exceed attempts")
    elif cmd in ("cached.operation", "owner.status"):
        slot = _choice(fields["slot"], {"idle", "running", "result_pending"}, "operation slot")
        status = _choice(fields["slot_status"], STATUS_NAMES, "slot status")
        _numbers(fields, "token slot_deadline_us", 0, U64_MAX)
        _numbers(fields, "slot_detail", I32_MIN, I32_MAX)
        _numbers(fields, "cleanup_owed temporary", 0, 1)
        occupied = slot != "idle"
        if (occupied != (fields["token"] != "0") or occupied != (fields["slot_deadline_us"] != "0") or
                (slot == "running") != (status == "IN_PROGRESS") or
                (slot == "idle" and status != "RESULT_NOT_AVAILABLE")):
            raise ProtocolError("operation slot evidence conflicts with its state")
    elif cmd == "cached.link":
        if "change_tracked" in fields and (fields["change_tracked"] != "0" or
                any(fields[k] != "0" for k in ("up", "resolved", "pause_valid", "pause_rx", "pause_tx"))):
            raise ProtocolError("ordinary FX sample cannot establish current link or partner state")
        _numbers(fields, "valid stale up resolved pause_valid pause_rx pause_tx", 0, 1)
        _timestamp(fields, "observed_valid", "observed_us")
        _choice(fields["negotiation"], {"disabled", "in_progress", "complete", "unknown"}, "negotiation")
        _choice(fields["duplex"], {"half", "full", "unknown"}, "duplex")
        _choice(fields["speed_mbps"], {"0", "10", "100"}, "link speed")
    elif cmd == "cached.settings":
        _choice(fields["trust"], {"UNKNOWN", "DIRTY", "VERIFIED"}, "configuration trust")
        _numbers(fields, "desired_valid observed_valid observed_stale", 0, 1)
        _numbers(fields, "desired_modes observed_modes", 0, 15)
        if _SETTINGS_SWAPS <= fields.keys():
            _numbers(fields, "observed_pair_swap observed_polarity_swap", 0, 1)
            if fields["observed_valid"] == "0" and any(fields[name] != "0" for name in _SETTINGS_SWAPS):
                raise ProtocolError("invalid settings snapshot carries port mirror bits")
        for scope in ("desired", "observed"):
            mode = _choice(fields[f"{scope}_mode"], {"an", "forced", "unknown"}, "settings mode")
            speed = _choice(fields[f"{scope}_speed_mbps"], {"0", "10", "100"}, "settings speed")
            duplex = _choice(fields[f"{scope}_duplex"], {"half", "full", "unknown"}, "settings duplex")
            if fields[f"{scope}_valid"] == "0":
                if (mode, fields[f"{scope}_modes"], speed, duplex) != ("unknown", "0", "0", "unknown"):
                    raise ProtocolError("invalid settings snapshot carries usable fields")
            elif mode == "unknown":
                raise ProtocolError("valid settings snapshot has unknown mode")
    elif cmd == "registers.read":
        _numbers(fields, "address value", 0, 65535)
        _numbers(fields, "devad", 0, 31)
    elif cmd == "capabilities":
        _numbers(fields, "valid copper fiber gigabit", 0, 1)
        _numbers(fields, "modes", 0, 15)
        _numbers(fields, "interfaces", 0, 7)
        if "fiber_modes" in fields:
            valid = fields["valid"] == "1"
            if ((fields["fiber_modes"], fields["copper_modes"], fields["modes"]) !=
                    (("12", "15", "12") if valid else ("0", "0", "0"))):
                raise ProtocolError("inconsistent FX capability masks")
    elif cmd in ("local.color", "local.quiet"):
        _numbers(fields, cmd.split(".")[1], 0, 1)


def _decode(line: bytearray) -> Record:
    if not line.endswith(b"\r\n"):
        raise ProtocolError("record is not CRLF-terminated")
    fields: dict[str, str] = {}
    for chunk in line[len(PREFIX):-2].split(b" "):
        match = _FIELD.fullmatch(chunk)
        if match is None:
            raise ProtocolError("malformed machine field")
        name, value = (part.decode("ascii") for part in match.groups())
        if name in fields:
            raise ProtocolError(f"duplicate record field: {name}")
        fields[name] = value
    if not COMMON_FIELDS.issubset(fields):
        raise ProtocolError("record is missing common fields")
    if fields["schema"] != "1":
        raise ProtocolError("unsupported schema")
    _numbers(fields, "boot", 0, U32_MAX)
    _numbers(fields, "req", 1, U64_MAX)
    _numbers(fields, "op", 0, U64_MAX)
    _numbers(fields, "detail cleanup_detail", I32_MIN, I32_MAX)
    if len(fields["cmd"]) > 64 or _COMMAND.fullmatch(fields["cmd"]) is None:
        raise ProtocolError("invalid command name")
    primary = _choice(fields["primary"], STATUS_NAMES, "primary status")
    cleanup = _choice(fields["cleanup"], TERMINAL_STATUS | {"none"}, "cleanup status")
    if primary in {"OK", "IN_PROGRESS"} and fields["detail"] != "0":
        raise ProtocolError("successful or admitted primary status requires zero detail")
    if cleanup in {"none", "OK"} and fields["cleanup_detail"] != "0":
        raise ProtocolError("absent or successful cleanup requires zero detail")
    _timestamp(fields, "time_valid", "time_us")
    _timestamp(fields, "deadline_valid", "deadline_us")
    if fields["deadline_valid"] == "1" and fields["deadline_us"] == "0":
        raise ProtocolError("deadline must be positive when valid")
    reason = _choice(fields["reason"], SYNTAX_REASONS | {"none", "backend", "callback", "format"}, "reason")
    if reason in SYNTAX_REASONS and (primary != "INVALID_PARAM" or fields["detail"] != "0"):
        raise ProtocolError("syntax reason conflicts with status or detail")
    if ((reason in {"backend", "callback"} and primary != "INVALID_CONFIG") or
            (reason == "format" and primary in {"OK", "IN_PROGRESS"})):
        raise ProtocolError("failure reason conflicts with status")

    kind, state, command = fields["type"], fields["state"], fields["cmd"]
    if state == "admitted":
        if (kind != "result" or primary != "IN_PROGRESS" or cleanup != "none" or
                fields["op"] == "0" or fields["deadline_valid"] != "1"):
            raise ProtocolError("invalid operation admission")
    elif state == "progress":
        if kind != "sample" or primary == "IN_PROGRESS" or fields["op"] != "0":
            raise ProtocolError("invalid progress record")
    elif state == "terminal":
        session = command == "session" and primary == "OK"
        if kind != ("session" if session else "result") or primary == "IN_PROGRESS":
            raise ProtocolError("invalid terminal record")
        if session and (fields["op"] != "0" or cleanup != "none"):
            raise ProtocolError("session handshake carries an operation or cleanup")
    else:
        raise ProtocolError("invalid record state")
    if command == "unknown" and primary not in {"INVALID_PARAM", "INVALID_CONFIG"}:
        raise ProtocolError("unknown command cannot succeed")

    record = Record(fields)
    _validate_payload(record)
    return record


class Decoder:
    """Incremental byte decoder with a stream budget and one bounded candidate buffer.

    An undecodable candidate permanently invalidates this decoder. Human lines
    are skipped as bytes, even when they are oversized or contain invalid UTF-8.
    The byte budget still includes all received noise. The caller owns records
    returned from each chunk and the separate request/operation correlation.
    """

    def __init__(self, max_bytes: int = 1048576):
        if type(max_bytes) is not int or max_bytes <= 0:
            raise ProtocolError("decoder byte budget must be a positive integer")
        self._max_bytes = max_bytes
        self._total = 0
        self._line = bytearray()
        self._noise = False
        self._closed = False

    @property
    def has_partial_record(self) -> bool:
        """Whether bytes received since the last LF could form a machine record."""
        return bool(self._line)

    def feed(self, chunk: bytes) -> list[Record]:
        """Read raw bytes and return complete records in arrival order."""
        if self._closed:
            raise ProtocolError("decoder already closed")
        if type(chunk) is not bytes or len(chunk) > self._max_bytes - self._total:
            self._closed = True
            raise ProtocolError("invalid byte chunk or stream byte budget exceeded")
        self._total += len(chunk)
        records = []
        try:
            for byte in chunk:
                if self._noise:
                    self._noise = byte != 10
                    continue
                size = len(self._line)
                if size < len(PREFIX) and byte != PREFIX[size]:
                    if size == len(PREFIX) - 1:
                        raise ProtocolError("machine record marker requires one space")
                    self._line.clear()
                    self._noise = byte != 10
                    continue
                if size == MAX_RECORD_BYTES - 1 and byte != 10:
                    raise ProtocolError("machine record exceeds 1024 bytes")
                self._line.append(byte)
                if byte == 10:
                    records.append(_decode(self._line))
                    self._line.clear()
        except ProtocolError:
            self._closed = True
            raise
        return records

    def finish(self) -> None:
        """Close the stream and reject a partially received machine candidate."""
        if self._closed:
            raise ProtocolError("decoder already closed")
        self._closed = True
        if self.has_partial_record:
            raise ProtocolError("unterminated machine record or prefix")
