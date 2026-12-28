# Application admission and raw frames on ESP32-P4X and ESP32-S31

This ESP-IDF application has one owner task and uses the framework timer for
link observations. It starts with a 100BASE-TX full-duplex advertisement.
A quiet cable, negotiation in progress or a policy mismatch leaves the
application waiting. The shared CLI reports management health, configuration
trust, observed link, session phase, generation and pending result.

Use the [build commands](../README.md) with a fresh configuration for
each target. Confirm `dp8382x_owner`, the selected board and USB Serial/JTAG.
The owner shares the [board profiles](../../../docs/board-profiles.md)
and closed gate with the [ordinary Ethernet example](../basic/README.md).
The first AN configuration sets and verifies both CR3 swaps. Keep both
swaps on any forced copper maintenance profile too. Confirm the fitted
silicon, PHY supplies, ENHANCED straps, address 0, reset and 25/50 MHz
clocks before admission. On S31 verify uniqueness of the default locally
administered Ethernet MAC address.
[First physical run](../../../docs/hardware-validation.md#first-physical-run)

With the gate off, the selected console provides identity, help
and local status while PHY GPIO, MAC and MDIO stay inactive.

## Shared CLI

Use the [console selection guide](../README.md#console-selection) for USB Serial/JTAG. Check the effective configuration and boot identity.
A dedicated pump handles bytes and the ESP log V1 hook queues ordinary lines.
The application owner serializes commands, all PHY access and frame service. [CLI guide](../../../docs/cli.md)

| Command | Owner action |
|---|---|
| `application status` | Copy the cached application and frame view. The query itself performs no MDIO. |
| `application admit` | Admit a session from current 100/full evidence. The owner assigns a generation on success. |
| `application release` | Close ingress, quiesce the frame queues and release the active or withdrawn generation. |
| `application send` | Queue the opt-in fixed test frame for a later turn in an active session. |
| `application stop` | After release and queue quiescence, stop and fence the framework for maintenance. |
| `application start` | Require the verified 100/full-only AN profile and reconcile the stopped SDK state. As at boot, disable MAC pause and confirm both advertised pause bits are clear before starting. A policy failure keeps the port stopped. |
| `owner cancel <token>`, `owner result [token]` | Request cancellation of the active operation or read the latest delivered outcome and possible effects. |
| `recovery reset pcs`, `recovery reinitialize none` | Use shared maintenance operations. Each has its own token, budget and terminal record. |

On an authorized fixture, wait for `phase=ready` and use `application admit`. A cable
pull withdraws the session when sampled. Reconnection alone leaves the old
generation withdrawn. Issue `application release` and `application stop` for
maintenance. If an operation is cancelled, wait for its terminal record before
requesting a separate restore. After verified recovery and `application start`,
a fresh resolved sample allows another explicit admission. Capture the new
generation and both operation receipts.

The clock domain is monotonic `esp_timer` microseconds. Link polling is set to
1,000 ms. The maximum sample age is 3,000 ms from the start of acquisition.
Owner checks target 100 ms and allow a maximum gap of 250 ms before withdrawing
an active session. A delayed task checks again when scheduled. Every queued
submission presents its original generation to `allowFrame`. The owner holds
the native evidence gate through the call to `esp_eth_transmit`.

Each owner turn calls the bounded shared console service. A cooperative CLI
poll executes at most one indivisible core batch and releases the controller
before the next turn. Backpressure retains pending terminal evidence while
owner servicing and cleanup can continue. `local console` reports queue
depths, drops and stalls. The pump reports input gaps on either
transport. Startup still uses its own 5 s, 2,048-frame owner
allowance. CLI operations use the limits in the CLI guide.

## Raw frame service

The owner installs one raw RX callback before framework start. The separate
basic example owns its own netif/glue. On this port the EMAC RX task copies
an admitted frame into a fixed queue, or drops it on contention, invalid
length, closed admission or capacity. The callback calls `free()` on every
path. There are four RX slots and four TX slots of 1,518 bytes, excluding FCS.
The minimum accepted length is the 14-byte Ethernet header. Each service turn
handles at most one RX and one TX. Status rendering and maintenance requests
do not send frames.

The owner counts untagged experimental EtherType `0x88B5` separately.
RX generation identifies when the callback acquired admission. The SDK can
deliver a frame captured earlier, even across a stop or a new session.
Applications requiring request/response correlation need a protocol identifier.

Both the board gate and `CONFIG_DP8382X_ENABLE_TEST_FRAME` default off. With
both enabled for a dedicated fixture, `application send` queues one 60-byte frame, using the
actual MAC source and destination `02:00:00:00:00:2A`. The single owner task
submits it at most once. `application status` displays application drops, DMA acceptance,
backpressure, cached link-down, the first SDK transmit error (`txfirst`) and
the latest SDK transmit result (`txsdk`). Check `txattempted` before using
the result. A later successful transmit sets `txsdk` to zero and preserves
`txfirst`.
If transmit returns cached link-down, the application reports that the
framework must restart and withdraws the current generation. Release it and
wait for any pending PHY result, then stop and request verified restoration
if needed. A successful `application start` clears the restart requirement.
A fresh post-maintenance 100/full sample allows another `application admit`.
A PHY UP sample alone can leave the SDK
transmit cache DOWN. Select the example's mutex-off TX
and unchunked cache configuration and a maximum log level of INFO for the
bounded submit path.

Release closes ingress. Before maintenance the owner makes one attempt to
discard outstanding session slots. A contending copy leaves maintenance
unadmitted. An RX callback can still finish freeing its SDK buffer or enter
later against the retained context. A DMA-queued frame may still be on its
way to the wire. Installed storage stays alive until system restart.
See the [application ownership guide](../../../docs/ethercat-integration.md).

For an approved [PHY campaign](../../../docs/hardware-validation.md), record
the exact image and console and confirm a reset-silent attachment. Use
`application release` for a raw session and `application stop` to establish
the framework fence. Require `phase=maintenance`, `maintenance=1` and
`retired=0` in `application status` before stopped-owner cases. The runner
leaves maintenance in place. A later owner decision to start or admit raw
frames requires restored settings, current readiness and a fresh 100/full
observation.

The stock image leaves the feature attestation hook unset. The
[diagnostic and control fixture cases](../../../docs/hardware-validation.md#feature-fixtures)
require an authorized fixture owner to establish the transmit drain, feature
grant, instrumentation and exit route for each case. Where two repeater
owners are involved, capture each owner's separate typed readback and restore
receipt along with the two-direction traffic and clock traces.
