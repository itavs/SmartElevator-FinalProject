# Task 10A hardware impact on approved requirements

The [SRS](SRS.md) remains authoritative. This review covers all 46 identifiers, including compatibility obligations unaffected by the hardware selection. The [software dispositions](SOFTWARE_VERIFICATION.md#requirement-dispositions) remain unchanged. The [hardware baseline](HARDWARE_BASELINE.md) lists candidates and reference connections. Proposed resolutions below are gates for later approval, not SRS amendments or evidence of physical acceptance.

## Optional devices and mandatory functions

| Decision | Conflict or gap | Proposed disposition |
|---|---|---|
| Stepper without encoder | Open-loop phase count cannot establish travel, rest or holding. FR-17 is proposed and conditional. | Document encoder applicability under OD2. Validate motion and position independently even if the encoder is omitted. Never fabricate consistency. |
| Optional reed and SG90 | A pulse is a request. One contact can leave opening, disconnection and intermediate positions indistinguishable. | Under OD4 require credible evidence of both endpoints, including disagreement handling. Without it inhibit travel and withhold service. |
| Deferred HX711 pins | A particular amplifier is replaceable. Required load validity and overload inhibition cannot be omitted. | Under OD5 require calibrated weight evidence from an accepted source. Unknown load blocks motion. |
| Range sensor and end limits | One valid range reading does not establish both travel protections, safe stopping or retention. | Qualify independent protective functions before loaded travel. No software coordinate or display substitutes for protection. |
| Optional indicators | LCD, seven-segment and LEDs may be absent. The required GUI must still identify commands, observations and faults. | Degrade only presentation. Escalate a shared-bus failure if a required measurement loses validity. |
| Shared ESP32-S3 | Allocation-only runs and isolated compilation cannot establish simultaneous timing or resource margins. | Keep OD10 open. Escalate failed qualification to the owner before considering a different deployment. |

## Traceability and proposed acceptance checks

The checks below identify the evidence needed when devices are selected, changed or omitted. Mandatory functions remain blocked wherever their evidence is missing.

| SRS | Impact | Proposed resolution and verification |
|---|---|---|
| FR-01 | Dispatch unchanged | Compare both inherited policies on identical observations. Never override a decision in a driver. |
| FR-02 | Independent device clocks | Preserve configured online release and canonical equal-time order. Repeat prefix tests under delayed telemetry. |
| FR-03 | Separate motion execution | Correlate each local visit to the PC schedule. Reject reordered authority. |
| FR-04 | Capacity refusal | Retain the accepted attempt and original clock across a fresh retry ID. |
| FR-05 | Arrival timestamp | Map confirmed destination-open evidence to the agreed clock once. Recompute the original cohort independently. |
| FR-06 | Three-floor physical baseline (0, 1, 2) | Demonstrate actual service by all three cars without overrides in a later model run. |
| FR-07 | Weight cannot identify a passenger | Approve correlated boarding evidence under OD6. Test absent and wrong-trip confirmations. |
| FR-08 | Range and door required together | Withhold completion until the assigned zone and open-for-alighting state are confirmed. |
| FR-09 | Door opening precedes exit | Release capacity exactly once on confirmed exit. Inject delayed and duplicate evidence. |
| FR-10 | Incomplete and failed visits | Preserve unfinished work and restricted export rejection. Keep C-02 and C-03 unresolved. |
| FR-11 | 28BYJ-48 direction and transmission | Validate both directions against independently measured motion on authorized visits only. |
| FR-12 | VL53L0X candidate | Calibrate every floor and test between-zone values, occlusion and invalid readings against T1. |
| FR-13 | Stop versus actual hold | Measure rest and drift under approved loads against T1, T2 and T8. A coil phase is insufficient. |
| FR-14 | Load cell interface deferred | Verify reference masses, invalid data, tare and T3 scaling without altering dispatch capacity. |
| FR-15 | Optional door contact | Verify open, closed and unconfirmed states with independent reference evidence and disconnected inputs. |
| FR-16 | Servo may stall | Require observed stop, opening, authorized service and closure before further travel. Test missing closure. |
| FR-17 | Proposed encoder check | If selected, test direction, discrepancy and missing feedback against T1. Otherwise record owner-approved non-applicability. |
| FR-18 | End sensing unresolved | Verify both ends separately and conflicting indications. Inhibit on uncertainty. |
| FR-19 | Optional local displays | Preserve GUI provenance, including unknown values. Never animate a command into confirmed service. |
| FR-20 | Asynchronous confirmations | Check session, revision, operation, visit and event validity before applying evidence. Replay duplicates. |
| FR-21 | Independent reporting intervals | Measure acquisition-to-display age under traffic against T4 and T6. Mark expired state unavailable. |
| FR-22 | Control link loss | Expose loss and outstanding assignments without silent substitution. Bound detection by T4. |
| FR-23 | Physical additions must remain optional in mock mode | Replay the four-floor software-only journey with no hardware dependencies. |
| FR-24 | Concurrent timelines | Retain overlap, order and one cohort under the approved OD7 clock mapping. |
| FR-25 | Physical evidence boundary | Audit each physical fact back to a verified source. Reject mixed synthetic evidence in physical operation. |
| NFR-01 | Standalone compatibility | Rerun inherited generated/imported, local, comparison, remote, GUI and restricted output regressions without a physical profile. |
| NFR-02 | Mock reproducibility | Preserve seed, four-floor fixtures, scripts and deterministic traces. Exclude live timing from replay guarantees. |
| NFR-03 | Driver isolation | Build the portable allocator independently. Keep GPIO and control inputs outside allocation contracts. |
| NFR-04 | Bounded work | Test queue saturation, retained authority and backpressure against T7. Never silently drop accepted work. |
| NFR-05 | GUI responsiveness | Verify lag and controls under sensor bursts and disconnected displays against T6. |
| NFR-06 | Combined deployment | Require T4, T5 and T7 evidence with diagnostics on and off, including worst-case fault load. |
| NFR-07 | Diagnostics | Preserve source, time, reason and affected work through controller faults and logging overload. Flag evidence gaps. |
| NFR-08 | Configurable geometry | Test alternative maps without recompiling dispatch. Reject stale calibration after geometry changes. |
| NFR-09 | Network restrictions | Retain default loopback and explicit permitted private binding. Recheck rejected public and wildcard addresses. |
| NFR-10 | Credentials and device data | Keep credentials, raw traces, identifiers, backups and generated configurations private. Review the release inventory. |
| SAF-01 | Unconfirmed door | Block departure or request stop and hold on loss of confirmed closure. Verify independently. |
| SAF-02 | Missing, stale or invalid range | Enforce local inhibition even if network traffic continues. Measure T2 and T4. |
| SAF-03 | Travel limits | Verify protected clearance at both ends including stopping displacement. Step counting alone cannot qualify this. |
| SAF-04 | Unknown or excessive load | Inhibit departure and respond during travel. Test disconnection and overload around T3. |
| SAF-05 | Communication failure | Require local watchdog response without waiting for a PC command. Verify actual rest and holding. |
| SAF-06 | Sensor conflict | Reject contradictory inputs, inhibit and preserve the reason. No inferred arrival. |
| SAF-07 | Unexpected drive | Require fresh authority after boot, cancellation or reset. Test duplicate, expired and mismatched visits. |
| SAF-08 | Automatic reconnection | Restore evidence, reconcile work and require deliberate recovery and fresh authority. Reconnection alone cannot move the car. |
| SAF-09 | Power loss | Require independent mechanical retention verified against T8. Software HOLD or energized coils cannot qualify it. |
| SAF-10 | Supervised emergency intervention | Require independent emergency intervention and measured stopping with retained load. Release alone cannot restart. |
| SAF-11 | Isolation | Verify controlled removal of drive energy, independent retention and inhibited restoration before acceptance. |

## Decision boundary

No waiver is proposed. A missing mandatory signal, protection or independent confirmation blocks the corresponding physical capability even when the particular device is optional. If an alternative changes the SRS, controller semantics, deployment or external contracts, obtain explicit approval before implementation. Carry [OD1–OD10 and T1–T8](PHYSICAL_READINESS.md#open-decisions-and-measurement-plan) forward. No physical threshold has been set.
