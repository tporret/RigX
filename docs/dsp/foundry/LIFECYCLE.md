# 0.9.831-F | Capture loading, switching and recall

## Ownership

The message thread owns selection, future polling, graph changes and
collection. The loader worker receives a file, type and rate by value.
It parses, constructs, resets and primes both networks for FOUNDRY.
Manual selections coalesce behind one running job per slot. Only the
latest requested file and type are retained. Superseded results and
exceptions cannot publish metadata. Clearing a slot drops its future.
Detached work can finish on the shared worker without touching the graph.

The audio thread takes a prepared pending pointer by atomic exchange.
A compatible swap runs both captures during a 10 ms fade. A completed
fade hands the old instance to the retirement pointer. A new fade
waits until the previous retired instance has been collected. Polling
on the message thread and the graph timer both drive collection.
Neither a worker future nor a filesystem operation enters ModelNode's
render path. A new latency or a change between amp and pedal processing
requires a graph node replacement. That transition is outside the
equal-latency continuity guarantee.

## State and recovery

Rate changes advance a generation even if the host switches back before
a timer tick. Outdated captures are bypassed and the control thread
queues automatic preparation once per generation. A pending result for
another rate is rebuilt. A failed automatic load does not spin. Repair
the file and reselect it to retry. Recovery depends on control-thread
polling and can include dry audio. This is not gapless rate switching.

DAW recall starts worker jobs during validation. The message thread
waits for prepared models before applying the recalled graph. This can
delay the editor or host recall, especially with multiple large files.
Host recall supersedes outstanding manual requests after validation.
The same installation path handles worker results and DAW recalls.
Interactive rig loads still reject unavailable assets before replacing
the current rig. No model weights or recurrent history are serialized.

Unavailable DAW slots retain their original state for re-save and
relink. captureLatency and captureHostHz record the last installed
FOUNDRY timing. When restoring at the same rate, positive integer delays
through 32768 frames use a dry delay placeholder. Older states, invalid
delays and different rates use zero added delay until relink. The
placeholder does not infer a new delay from a missing file.

## Verification

Run RigXFoundryLifecycle, RigXNAM, RigXModelSwap, RigXRealtime and
the persistence tests in Release. The lifecycle test runs a dual-mono
64-frame render thread while the message thread alternates two tagged
Linear fixtures 32 times, publishes another replacement and recalls
the original rig over a pending malformed load. It checks sample bounds,
opposite channel polarity and a maximum adjacent step of 0.00014.
Thread-local C++ new/delete counters cover the measured render calls.
They do not establish absence of every allocator, scheduling stall or
lock in JUCE, third-party libraries or an external DAW.

Additional cases cover invalid and superseded requests, clearing while
loading, a rate change during a load, a round trip between polls, missing
capture re-save, relink, retained delay by stereo impulse and a different
rate fallback. RigXNAM checks automatic 48 to 44.1 kHz A2 recovery and
130 frames of conversion latency.

## Windows x64 Release observations

The full suite passed 127/127. Ten consecutive lifecycle runs covered
480,449 concurrent 64-frame blocks with no observed continuity or
tracked allocation/free failures. The [separate timing run](LIFECYCLE_0.9.831-F.csv)
used RigXTests --realtime without parallel CTest jobs. It exercises A2,
FORGE, dual IR, chorus, delay, reverb and master processing. Each of
nine settings includes 300 warm-up and 1000 timed blocks. No timed
block exceeded its budget in that run. The tightest margin was about
30 microseconds at 96 kHz / 32 frames. These are local observations,
not a scheduling guarantee or external DAW validation.
