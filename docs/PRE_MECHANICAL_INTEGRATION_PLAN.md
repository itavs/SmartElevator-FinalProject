# Task 10A pre-mechanical integration plan

**Approved Task 10A planning record.** Only the [hardware baseline](HARDWARE_BASELINE.md), [SRS impact analysis](HARDWARE_REQUIREMENTS_IMPACT.md) and [native review](TASK10A_NATIVE_ESP_IDF_REVIEW.md) are in scope. The following sequence defines future gates. No adapter, wiring, powered trial, partition migration or mechanical design is authorized.

## Execution ownership

The PC retains online release, executable visit ordering, passenger records and evaluation. The existing allocation session continues to select one car for each accepted attempt. The physical controller is the sole local authority for motion and interlocks. It consumes coherent observations and correlated work, then issues bounded requests to adapters. Keep execution messages distinct from the allocation protocol. Reuse the native ESP-IDF environment and FreeRTOS primitives. The following responsibilities do not mandate one task per row or fix priorities, affinity or deployment.

| Responsibility | Timing owner and work | Delay and failure handling |
|---|---|---|
| Stepper | Dedicated phase scheduler driven by absolute deadlines, independently cancellable | Invalidate obsolete generations, suppress overdue work and report deadline faults |
| Distance | Acquisition service schedules ranging and readiness checks against its own monotonic deadlines | Bound bus waits, retain true sample age and report missing, invalid or stale data |
| Control | Controller receives explicit events plus independent periodic watchdog checks | Check existing deadlines before accepting refreshed evidence. Process critical signals ahead of new commands |
| Weight | Load service follows conversion readiness with a separate timeout and tare state | No busy waiting. Never translate unavailable mass to an empty car |
| Servo | Single LEDC owner applies an authorized pulse. Hardware generates the 50 Hz waveform | Separate motion timeout and contact confirmation. Report update failure and unknown position |
| Display | Lower-priority refresh consumes latest confirmed snapshots independently of ranging | Coalesce work and skip stale refreshes. Keep optional indicators out of safety decisions |
| Network | Wi-Fi/TCP session owns socket waits, framing and allocation requests. Execution supervision has its own heartbeat | Bound backlog, preserve accepted decisions and fail explicitly on loss. No local fallback |
| Diagnostics | Deferred bounded logging consumes records outside timing-critical paths | Rate-limit routine messages and count losses. Preserve fault context and flag incomplete evidence |

Use monotonic acquisition, receipt and consumption times. Keep independent channel ages when combining samples. Never mark an old value fresh because another sensor updated. Until OD7 is resolved, no hardware timestamp is automatically a simulation time. Determine periodic rates, maximum lateness and queue depths by measurement against T4–T7. A 20 ms reference ranging budget, 200 ms sensor timeout and one-second screen interval are prototype settings only.

## Independent motor timing

**Preferred candidate for evaluation:** [ESP-IDF GPTimer](https://docs.espressif.com/projects/esp-idf/en/v5.5.6/esp32s3/api-reference/peripherals/gptimer.html). The reviewed 100 Hz OS tick has a 10 ms period. It cannot directly express 1.5 ms steps. Controller event spacing is also variable. GPTimer offers hardware alarms and configurable resolution. Evaluate microsecond resolution and measure alarm-to-output jitter before selecting the delivery path. [ESP Timer](https://docs.espressif.com/projects/esp-idf/en/v5.5.6/esp32s3/api-reference/system/esp_timer.html) remains useful for timestamps. Task-dispatched callbacks share a dispatch task and may be delayed.

1. **Authority.** A single scheduler owns phase, generation, direction, next deadline and remaining authorized budget. Accept only current controller authority with a bounded step count, expiry and travel envelope. An alarm callback must perform bounded ISR-safe work only. Evaluate notification to a dedicated worker against actual jitter. Verify interrupt priority, cache behavior and stop latency before considering any ISR-side output. No bus, logging, heap allocation or networking in the callback.
2. **Reference sequence.** IN1 is the least significant bit. Preserve cyclic masks 1, 3, 2, 6, 4, 12, 8, 9 and traverse in reverse for the opposite direction. The reference advances before writing. Preserve a configurable **1500 microsecond** initial interval and the prototype's 1000–10000 microsecond range in 250 microsecond increments for comparison. These values do not authorize a speed or infer a floor.
3. **Ramp and reversal.** Determine permitted acceleration, deceleration and reversal constraints from later characterization. Prepare bounded interval changes outside the interrupt. Never reverse by flipping a sign on a live trajectory. End prior authority, confirm rest and retention, reconcile phase and position, then require a fresh authorization. Unknown phase or lost position blocks restart.
4. **Deadlines.** Compare actual delivery with each planned deadline, count misses and capture worst lateness. Advance the schedule from planned time only while within the accepted budget. Never issue catch-up bursts. Invalidate expired work and escalate a missed safety deadline to the controller. An unqualified timing budget is a deployment blocker.
5. **Fault precedence.** Emergency, protection loss, invalid evidence, watchdog expiry and cancellation take precedence over a coincident step. Latch inhibition, revoke the active generation, cancel pending alarms and reject stale notifications at the output boundary. Check cancellation races and in-flight updates. Independent protection must cover software failure. Neither dropping coil power nor retaining a phase establishes physical holding.
6. **Completion.** A completed pulse budget ends the command, not the journey. Report commanded phase separately from measured position, rest, retention and door state. Preserve incomplete work and require explicit recovery. Never reuse the preview recorder as an output driver.

## Shared I2C and fault containment

One native I2C master owner manages both device handles at 100 kHz. Schedule ranging before display work and check the time until the next sample before accepting a bounded LCD chunk. A transaction in progress cannot be preempted by queue priority. Budget its worst duration including clock stretching, driver waits and retry overhead. Use finite timeouts and bounded retries. Do not hold the bus while waiting for a range conversion or sleep inside the controller.

On a display-only NACK, mark the display degraded and defer refresh. On sensor failure or bus lockup, publish unavailable evidence promptly. A separate watchdog must detect aging even if the bus owner stalls. Inhibit through the controller when required evidence expires. Recovery requires quiescent ownership, bounded reinitialization, fresh observations and deliberate reconciliation. No reinitialization may automatically resume motion.

## Proposed review sequence

| Gate | Evidence required before the next approval |
|---|---|
| 10B | Review candidate capabilities, GPIO conflicts, supply and logic assumptions, disconnected states and protection needs. Keep unresolved choices visible. |
| 10C | Review native adapters with outputs disabled by default, isolated compile/link checks, negative tests and no inherited protocol changes. |
| 10D | Only with separate bench safeguards and authorization, assess individual components without suspended loads. Record calibration limits, disconnection and fault behavior. |
| 10E | Exercise combined allocation, observation, display and logging load with diagnostics on and off. Review jitter, queue pressure, minimum heap, largest block, per-task stack, resets and image growth. Escalate OD10 if margins fail. |
| 10F | Verify PC/controller correlation, stale data, duplicates, loss, restart and no fallback independently of allocation transport. Use software peers before any separately authorized device work. |
| 10G | Review mechanical design and final configuration only after the preceding evidence. Revisit geometry, transmission, retention, limits, isolation and calibration before integration. |

Task 11 retains integrated calibration and safeguard verification. Task 12 retains end-to-end acceptance. Task 13 retains the report and demonstration. Bench evidence cannot qualify a loaded model. Each gate needs explicit authorization under the [roadmap](../ROADMAP.md).
