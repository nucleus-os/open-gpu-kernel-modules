# Nucleus NVIDIA display qualification

This branch targets the open 620.85.02 stack on Ubuntu 26.10, x86-64,
7.3.0 generic kernels. The candidate pairs nvidia-modeset and nvidia-drm.
Ubuntu owns the other modules, firmware, userspace and both stock DKMS installations.
Keep a distinct, bootable stock kernel until physical qualification completes.

## Implementation series

**Implementation Candidate 5** uses `620.85.02.nucleus26`. During one
pending timed primary flip, try a nonblocking update of the existing
cursor's position without requesting an event or an out-fence. Keep the
same cursor framebuffer, geometry and composition. The driver sends
only position to NVKMS and keeps the original completion queue intact.
The ordinary Nucleus compositor still waits before submitting timed work.
Repeat the [physical cursor comparison](https://github.com/nucleus-os/nucleus/blob/e10bcf1cb/docs/graphics/native-render-qualification.md#candidate-4-wayland-deadlines-and-cursor-contention)
and confirm an intervening scan with an independent checksum. Verify
that an image change, a second primary or an event request still gets
busy while the original flip remains pending. Check its completion
identity and the following untimed frame. Physical qualification is open.

Candidate 4 uses `620.85.02.nucleus25`. The paired
modules check a shared KAPI revision because the request layout changed.
The transient CRTC property `NV_NUCLEUS_EARLIEST_PTIMER` takes an absolute
64-bit GPU timestamp in the raster event clock domain. Zero is untimed.
Validation requires one changed fixed primary on the measured mode and
a calibrated future time within 9 ms. A real commit validates again
and programs the original threshold. No probe, tracing or clock boost
is required. The threshold controls eligibility. It cannot guarantee a
particular refresh. Keep ordinary flips untimed during qualification.

Candidate 3 uses `620.85.02.nucleus24`. Candidate 2
(`d1dba0b`, `620.85.02.nucleus23`) matched the accepted primary start
and removed the synchronous per-flip RM query. Candidate 1
(`a9cdebb`, `620.85.02.nucleus22`) matched 12 programmed thresholds
but assigned one stale reference when a control missed a refresh.
Keep Research Candidate 21, revision `1fa990c`, package
`620.85.02.nucleus21` as the baseline. Advance the suffix in
[`build`](build) and [`dkms.conf`](dkms.conf) together when preparing
each subsequent build. Verify both build IDs even when both source
versions match the previous pair.

The [implementation plan](https://github.com/nucleus-os/nucleus/blob/8cbfa901ab5f17ad0be7bd62ffc9df02ce6dd887/docs/desktop/compositor/nvidia-display-driver-plan.md)
owns sequencing and exit criteria. The [research baseline](https://github.com/nucleus-os/nucleus/blob/8cbfa901ab5f17ad0be7bd62ffc9df02ce6dd887/docs/graphics/native-render-qualification.md#nvidia-display-baseline)
records the physical evidence. The driver reports observations and
enforces requested constraints. Nucleus owns presentation policy.

| Capability | Evidence on the RTX 4090 | Remaining limit |
| --- | --- | --- |
| Clock and image | Ordered feedback matched 329 composed and 201 uncovered direct submissions across separate fixed 4K 120 Hz runs. | Verify each new mode, layer combination and clock epoch. |
| Cursor | 58 stores produced 56 distinct checksum changes. Two writes shared their next active line with a successor. | A store cannot establish latch time. |
| Earliest presentation | One 12 ms threshold held a ready image through an earlier refresh. Six successors cleared the gate. | Sweep both sides of the boundary with independent fence timing and untimed references before and after. |
| Idle | Silent writes advanced without a GPU interrupt inside the quiet window. | Physical count continuity and power cost remain unknown. |
| Recovery | The paired replacement rehearsal passed and normal handoff restored plane color. | Exercise recovery boot, live rollback and abnormal handoff. |

Start with [build and rehearsal](#build-and-rehearse), [staging](#stage-one-boot-target)
and [recovery](#recover). Keep the [patch series](#patch-series) reproducible.

## Build and rehearse

Install the matching Ubuntu open NVIDIA DKMS package, headers for both
kernels, build-essential, git, dkms, libelf-dev, kmod, zstd, openssl,
initramfs-tools-core, mokutil and Python 3. Run as an ordinary user from
the checkout root. Choose an installed stock recovery kernel distinct
from the running target. Check that you can reach its GRUB entry.

```bash
target=$(uname -r)
recovery=7.3.0-11-generic
nucleus/build "$target"
```

Use the exact path and digest printed for the new candidate. The digest
identifies the reviewed unsigned bytes. Verify the checkout before using
the privileged command. A digest alone cannot establish trust in a build.

```bash
build=/absolute/path/to/build.directory
modeset=replace_with_modeset_sha256
drm=replace_with_drm_sha256
python3 -I nucleus/driver rehearse --kernel "$target" --recovery "$recovery" --build "$build" --sha256 "$modeset" "$drm"
```

Each build under `nucleus/out/` contains a reproducible source tarball and
a private DKMS tree. The build adds the target's nvidia core exports as
`core.symvers` after packaging. CI supplies the full build's
`kernel-open/Module.symvers` as the second argument instead of reading
installed DKMS exports. Never run system DKMS install on this package.
The rehearsal checks installed ABIs and boot images, signs with a throwaway
key and exercises selection, rollback and failure recovery under a temporary
root. It cannot exercise Secure Boot enforcement, modesetting or scanout.

## Stage one boot target

The staging command requires the enrolled Ubuntu MOK and its private key
under `/var/lib/shim-signed/mok/`. It refuses an initramfs containing
either display module. It signs private copies, writes the pair under
`updates/nucleus/` with matching rules under `/etc/depmod.d`,
and regenerates that kernel's module indexes. Loaded modules remain active.
The overlay persists until rollback, even when vblank is disabled.

```bash
sudo /usr/bin/python3 -I nucleus/driver stage --kernel "$target" --recovery "$recovery" --build "$build" --sha256 "$modeset" "$drm"
```

When a signed Nucleus overlay is already selected, use `replace` in place
of `stage` after rehearsing the new build. It swaps the module directory
atomically and restores the previous layout if indexing or selection
checks fail. The rule and indexes are separate writes. Keep package
management and reboot outside this operation.
After success, rollback still returns to stock. Retain the previous
unsigned build and digest to reproduce a comparison.

Save work and boot the target normally. The Nucleus module enables
vblank by default. Leave GRUB and system modprobe configuration unchanged
so the stock recovery kernel keeps its own defaults. For a negative
admission test, add `nvidia-drm.vblank=0` to the target's command line
for one boot. Nucleus should refuse NVIDIA scanout for that boot.

After a normal boot, verify the loaded module from the checkout using
the original target and recovery releases.

```bash
python3 -I nucleus/driver verify --kernel 7.3.0-15-generic --recovery 7.3.0-11-generic
```

Verify checks module selection, build ID, versions and vblank enablement.
Keep the build ID check even when DRM source versions match. Changes to
the shared observation layout can change the import CRC and both binaries
without changing DRM's reported source version.
Check CRTC capability and physical presentation separately. Use the stock
comparison build of Nucleus for the reference run. Record mode, clock
policy, load, timestamp residuals, zero sequences, counter continuity and
color state across handoff before changing scheduling. A successful boot
alone leaves those questions open.

## Recover

If the target fails, choose the recovery kernel in GRUB without editing
its command line. Run rollback from either kernel with the **original**
target and recovery arguments. Reboot the target to load stock again.

```bash
sudo /usr/bin/python3 -I nucleus/driver rollback --kernel 7.3.0-15-generic --recovery 7.3.0-11-generic
```

Roll back before NVIDIA package changes, kernel removal or rebuilding the
initramfs. If an initramfs has since absorbed the overlay, regenerate that
image after restoring stock selection and inspect it before booting. Each
new ABI needs its own build and qualification.

## Image event contract

With immutable CRTC property `NV_NUCLEUS_IMAGE_ABI=1`, set the transient
atomic boolean `NV_NUCLEUS_OBSERVE` on a commit with a flip event and a
nonzero cookie. Test-only never reserves. Eight tickets per CRTC bound
the independent observation lifetime. Rejection unwinds reservations.
On acceptance, read both standard completion and private event
`0x80004e01` from the submitting DRM file in either order. A ticket waits
up to 50 ms for evidence before scheduling delivery. The event does
not delay flip processing, signal a fence or acquire a vblank reference.

The 64-byte native-endian payload includes the DRM type and length,
64-bit cookie, four 32-bit fields (CRTC ID, status, submitted content
layer mask and observed mask), then four 64-bit nanosecond fields
(BEGUN and raster in GPU time, projected first active line in monotonic
time and calibration uncertainty). Only status 1 carries a projection.
Status 2 means no start, 3 unsupported configuration, 4 failed apply,
5 a start outside the sampled blank and 6 unavailable clock conversion.
There is no hardware sequence claim. The error covers the clock fit
alone. Compare the original GPU timers with phase 28 and live checksum
transitions before using a projection for any policy.

Exercise fixed progressive 3840×2160 at 120 Hz with a single primary.
Expect an unsupported result at modeset, on overlay transitions and
under VRR. Verify with tracepoints disabled too. Check last-frame idle,
detach with outstanding work, file close, reattach, reservation failure
and simultaneous requests from independent devices.

## Clock conversion

### RM sample interval

The CPU PLATFORM_API path in [RM](../src/nvidia/src/kernel/gpu/subdevice/subdevice_ctrl_timer_kernel.c)
returns one GPU read bracketed by the closest two of four consecutive
raw CPU timestamps. It reports their integer midpoint rounded down.
For an outer query from B to A with returned midpoint M, the selected
interval width cannot exceed the smallest of `floor((A-B)/3)`,
`2*(M-B)+1` and `2*(A-M)`. Round half this bound up for the radius.
The first bound follows from the three adjacent intervals. The others
bound each half using the position of the midpoint. This is an upper
bound, not a measurement of the chosen interval.

Verify those semantics and the [raw clock source](../src/nvidia/arch/nvalloc/unix/src/os.c)
before changing RM versions. This applies only to local CPU correlation.
Keep tracing the outer timestamps so the bound can be checked independently.
Check phase 13 decisions and phase 11 projection errors after idle. Reject
unbracketed samples, outer calls lasting 100 ms or longer and selected
interval bounds over 100 µs. No retry or timer change is required.

### Raster clock qualification

Each device anchors raw CPU time to the latest accepted RM pair. Fit the
rate over at least two seconds. Closely spaced modesets update the anchor
while retaining a separate baseline. The active refresh timer requests
two seconds during acquisition and ten seconds while tracking. Releasing
the core channel clears history, including on suspend. Timer regressions,
inconsistent rates or more than 30 seconds since the baseline restart
acquisition. Failed queries and rejected [clock intervals](#rm-sample-interval)
clear the fit.

These are experimental guards. The maximum skew is 500 ppm plus sample
uncertainty. The projected error includes the current anchor radius,
the two fit radii scaled by distance, 5 ppm of assumed residual drift
and rounding. It excludes line timing and panel response. It cannot
prove a bound on unobserved clock changes. Reject errors above 250 µs,
anchors older than 12 seconds, triggers over 100 ms from the read and
future triggers. A first active line after the read is legitimate.
Only tracking supplies a hardware timestamp. All other states return
zero for DRM software estimation. No new precision claim is exported.

Build `nucleus/clock-test.c` with the CI flags. For offline replay pass
`--replay` and stream six headerless decimal CSV columns in callback
order, one slot per raster observation on one device. Supply
`cal_before_ns,cal_cpu_raw_ns,cal_after_ns,cal_gpu_ns,raster_timer,sample_raw_ns`.
Output is clock state, projected trigger, estimated error, GPU span
and CPU span. Start a new process at every clock epoch. A trace can
omit calibrations between callbacks. Compare live state and spans
before attributing differences to arithmetic. On hardware verify
cold start, repeated head registration, idle return, suspend and
recovery. Count every software estimate separately from hardware time.

### DRM vblank accounting

The atomic commit computes DRM timing constants from the adjusted mode
after state swap and before applying the new configuration. Check phase 12
against phase 11 raster totals and pixel clock on each fixed progressive
mode. Compare counts across idle, repeated timers and handoffs. Separate
software fallback, accepted hardware time and unchanged stored time.

Phase 12 records the CRTC timing and count snapshots around DRM
accounting without changing the number of calls or vblank references.
The driver samples the CRTC frame and line durations, counter mask and
hook, modeset state, offered monotonic time and software count before
calling DRM. Afterward it records the handler result and a coherent
count and timestamp pair. The tracepoint runs outside the timestamp lock.
The two snapshots do not hold the lock across the core call. Exclude
overlapping modesets, interrupted captures and mismatched core events.

On a single fixed progressive output, compare repeated GPU timers and
idle gaps to the sequence delta. A handled callback with a nonzero
offered timestamp, no hardware counter and zero frame duration is a
candidate for DRM's one-per-interrupt path. Check the actual event and
stored timestamp. Never infer a hardware count from a callback count.
Repeat with the checksum fixture, which can delay event delivery.

Phase 13 reports per-device calibration decisions even without a mapped
primary slot. Decode `cal_reason` using `enum NucleusCalibration`. For RM
queries, `result` is the RM status, the four calibration fields hold the
attempted sample and the spans describe the resulting fit. Teardown
clears a live anchor. A discontinuity records the previous anchor and
offending raster timer. Follow acquisition through the first phase 11
tracking projection. A successful fit alone does not guarantee one.

Keep the baseline free of counter queries. NVKMS increments
`vblankCount` on callback dispatch in `nvkms-modeset.c`. RM's
`dispcmnCtrlCmdSystemGetVblankCounter_IMPL` in
`disp_common_kern_ctrl_minimal.c` can register a persistent callback
and renew its timeout, even when reading the GSP shared count. Its
contract leaves the value undefined while vblank is inactive. Qualify
any passive source across interrupt disable, wrap and reset before
exposing a DRM counter hook.

## Image and cursor diagnostics

### Notifier experiment

Enable the ftrace event `nucleus/nucleus_display` only for a capture.
There are no notifier writes, waits or changes to presentation feedback
in this probe. The device semaphore protects the KAPI observations.
The raster reader uses a separate lock and skips ambiguous GPU mappings.
Both paths revoke access before unmapping.

Group phases by GPU and kernel task in trace order. Atomic ioctl entry
and return (1 and 2) bracket validation and submission. A real apply (3)
precedes plane records (4) with head, layer, CRTC, framebuffer and fence
identity before fence conversion. An arm (5) samples the selected slot
before submission. Disable (6) advances the index without arming a slot.
Treat these assignments as provisional until KAPI success (7). Failure
(8) invalidates the attempt. Test-only calls can end without an apply.

Each callback (9) identifies a head and layer only. Compare both slots
with the pre-submit observations, preserving each attempt as a separate
generation. Never pair by the latest slot alone. The two state words
carry status in bits 31–30 and present count in bits 7–0. The low/high
words are raw timer halves. Reject disagreement, unstarted or reserved
status, low word 1, high word 0, unchanged timestamps and ambiguous reuse.
Even stable values need independent image and clock validation. The
eight-bit count measures layer presentations, not physical retraces.

The peer (10) samples the opposite slot immediately before arm or
disable. It can reveal the previous slot's state after a long hold
even if raster interrupts stopped. Raster samples (11) inspect both
primary slots during an existing deferred raster callback. They carry
the GPU semaphore value in `raster_timer` and its first-active-line
conversion in `active_raw_ns` before DRM's raw-to-monotonic correction.
The two slot reads are sequential. Neither records the write instant.
Check for missing or repeated raster values and incomplete pairs.

The experimental trigger changes interrupt timing on every head using this
semaphore even when tracing is off. Line zero applies when blanking ends
there. The driver still rounds down each line period before multiplying by
the remaining line count. Check the traced timings and offset against the
mode. Compare the GPU trigger converted with the recorded RM sample to
`sample_raw_ns` after the notifier read. The two raw readings around the
calibration request bound request duration only. They cannot bound drift
since calibration or establish optical scanout.
No reader requests a vblank reference or changes the notifier state.

Compare each slot against its own pre-submit observation. A stable
BEGUN word only becomes a candidate when the timer is valid and fresh.
Distinguish samples during submission, between return and callback,
during a hold and at replacement. Validate against the later FINISHED
timer and independent image evidence. A missing BEGUN sample cannot
rule out a shorter transition between observations.

### Layer observation

Trace an ordinary fixed-mode flip workload with the probe disarmed. Match
phase 28 by GPU, apply ID, head, layer, slot and framebuffer. Result 1
binds a provisional image before submission. Require phase 7 acceptance,
a stable FINISHED baseline and a nonzero framebuffer. Result 2 records a
newer stable BEGUN timer on an existing raster callback. Result 3 confirms
that timer at FINISHED, possibly during slot reuse. Count conflicts (-1),
unresolved replacements (4) and missing observations separately. Check
the raw words against the recorded timer and independently reconstruct
primary starts from phase 11. A second slot can arm before the first starts.

The state belongs to the mapped device. Modesets drop pending observations.
No new interrupt, DRM event, vblank reference or userspace ABI is involved.
Neither a start nor a matching finish establishes first visible light.

### One-shot probes

Run unarmed resize and held markers first. Phase 14 brackets callback
registration (1 start, 2 success, -1 failure, 0 unregistered). Phase 12
includes the previous stored time and whether the first callback is
still pending. Flag a jump from time zero and inspect the preceding
registration. Never credit elapsed uptime to a new display binding.

For a separate traced experiment, root writes one unsigned decimal
value to `/sys/module/nvidia_modeset/parameters/nucleus_probe`.
Use 256 times the GPU id observed in phase 11 plus the probe number.
Zero disarms a pending request. The next supported owner checksum
on that GPU while tracing consumes it. Verify consumption and the
trace even when the requesting application succeeds. A failed or
skipped fixture can leave the request armed. Clear it before any other run.

| Probe | Evidence in phase 16 values A, B, C |
| --- | --- |
| 1 | Compositor, raster generator and output CRC in DMA order |
| 2 | Diagnostic raster frame, line and pixel |
| 3 | Low-power frame count, LOADV count, success mask (require 3) |
| 4 | RM vblank count without the low latency hint |
| 5 | RM vblank count with the low latency hint |
| 7 | Probe 1 with the bounded primary threshold sweep, reported as CRC |
| 8 | Probe 1 with controlled submission times and no hardware threshold |

Phase 15 begins one device experiment. Phase 17 ends it with sample
count and result (0 completed, -1 invalidated, -2 setup failure).
Require uninterrupted indices from zero. A completed counter probe
requires two successful RM statuses independently. Their raw CPU
brackets are in cal_before_ns and cal_after_ns. Unsupported controls
and zero-filled failures provide no counter evidence. Leave the display
idle between the two reads nine seconds apart. Verify interrupt expiry
in the trace. The RM queries themselves may renew callbacks.

CRC uses a single C3 notifier for one second. Phases 18 and 19 bound
the interval after start and before stop. Entry timestamps are drain
times. Do not assign them to refreshes. Reject empty, overflowed,
truncated or interrupted captures. A second checksum, modeset or
teardown cancels the experiment. Correlate transitions only after
independently locating a frame boundary. No probe supplies a DRM counter.

### CRC timing

Use the existing one-shot CRC probe with the static marker fixture.
Phase 29 samples the next compositor word on an existing raster callback
between phases 18 and 19. Head identifies the hardware head. Value C
identifies the API head for comparison with the raster timer. Values A
and B are ordered reads bracketed by cal_before_ns and cal_after_ns in
raw CPU time. Result 1 advances the index on two equal nonzero reads.
Zero means both reads were zero and -1 means the reads differed.
A true zero checksum stalls live observation. Each callback examines
at most four entries, including any unfilled entry.

Require the completed phase 16 dump to match the entire live prefix.
Check the first changed entry against independently held image references.
A read before the estimated first active line bounds when the CRC was
already available. Never assign a frame from an empty word, a late read,
the drain time or a presumed fixed delay from scanout to DMA visibility.

### Cursor stores and timed flips

On the submitting thread phases 30 and 31 bracket atomic check. Phase
32 precedes plane preparation and phase 3 follows successful preparation.
Phase 33 records a cursor move. Values A and B are signed 16-bit hotspot
coordinates encoded in the low half words. In CPU raw nanoseconds,
`cal_cpu_raw_ns` precedes both FIFO waits and `cal_before_ns` and
`cal_after_ns` bracket the CPU store to Update. Posted writes can reach
the engine later. Never assign a presentation time from this bracket.

Probe 7 uses the probe 1 CRC format and lifetime. Only arm it for a
static desktop with one primary and no overlays on the measured fixed
4K 120 Hz mode. During capture at most 37 eligible kernel flips
alternate untimed controls with 18 threshold attempts. There is no
userspace timer argument. Modesets, test-only requests, HeadSurface,
VRR, tearing, multiple heads in a request and dirty secondary layers
cannot consume a step. The deadline lives only in the temporary request.

Phase 34 records the zero-based step in `sample_index` and the current
primary binding in `apply_id`. Even steps are controls (result 0).
Only the control generation's fresh BEGUN in a calibrated blanking
interval anchors the following odd step. Require the later FINISHED
to corroborate BEGUN and `raster_timer` to match the control
image's observed start raster. Center the sweep one period later at the
measured BEGUN offset, 8,333,333 − 21,360 ns from that anchor.
Apply offsets −500, +500, −100, +100, −20, +20, −2, +2 µs twice,
then −500 and +500 µs for the late controls.

Use the device clock fit to project the target into raw CPU time.
`cal_before_ns` and `cal_after_ns` bracket the local binding lookup
and projection. No synchronous RM query runs here. Compare
`projected_raw_ns` with the bracket end, allowing `clock_error_ns`.
Result 1 requests the exact GPU threshold in `layer_timer` with at
most 9 ms projected lead. Result 2 preserves an expired target and
result 3 marks overlap with clock uncertainty. Both leave the flip
untimed. Count the latter as unresolved. Result −1
consumes an invalid sample without programming a delay. Phase 35 records
the window timer in `layer_timer` and present control in value A.
Verify bit 8 and the timer clear on every untimed flip. Reject missing
or inconsistent steps. Check layer starts, fence timing and CRC
transitions independently. No callback predicts an actual latch.

### Ready primary submission

Probe 8 uses the same 37 eligible primary flips and fixed mode as
probe 7. Use a stationary cursor and no competing outputs or clients.
Phase 34 carries probe 8, the current apply ID and the zero-based step.
Even controls through step 34 set the lead in value A. Only a fresh
calibrated BEGUN on that binding can supply the reference. Step 36
ends the sequence. All windows must have a zero timer and bit 8 clear.

The same submitting task's next nonblocking atomic page flip consumes
one release before DRM takes locks. A test-only request cannot consume
it. The wait aims 900, 250, 600, 300, 500, 350, 450, 375 and 400 µs
before the second following active line, then repeats. Never roll an
expired release forward. The requested sleep is bounded to 17 ms.
The scheduler can return later. The next eligible flip, teardown or
mapping reset clears unconsumed state. A consumed wait holds only
copied scalar values. Reject unrelated commits or configuration changes.

Phase 36 carries the control ID, raster and active raw time, requested
lead, projected release, raw wait bracket and whether a sleep was
requested. Phase 37 brackets the UPDATE kickoff on the window (A=0)
or core (A=1), with old and new PUT offsets in B and C. Compare the
last posted CPU write to the observed target raster in raw time. Include
calibration error and bracket width. A posted store does not establish
device consumption. Require independent CRC alignment before drawing
any conclusion about the image.

## Idle and retrace continuity

### Console-only idle control

Disarm probes before the baseline. Start with
`python3 -I nucleus/idle --inspect PCI` using the full domain-zero PCI
address of the GPU driving the display. Check the active framebuffer,
mode and MSI vectors. Run `sudo /usr/bin/python3 -I nucleus/idle --preflight PCI`
to test one sequence notification and private tracefs access. This
desktop check cannot establish idle behavior.

For one boot, remove the splash option and append
`systemd.unit=multi-user.target vt.global_cursor_default=0` at the boot
menu. Leave the regular boot entry unchanged. Sign in on a local VT
and wait for startup to settle. Keep the kernel framebuffer on one
display. Do not start a desktop, GPU monitor, compositor or renderer.
Run `sudo /usr/bin/python3 -I nucleus/idle PCI` and retain its JSON
outside the source tree. Do not type or switch VTs during the capture.
Return to the usual desktop by rebooting normally.

The tool reads the existing progressive mode and waits for earlier
activity to drain. It samples GPU-wide MSI counts for five seconds,
requests one CRTC sequence event, samples for two seconds during
callback service, waits five seconds, samples ten seconds after
shutoff and requests a second event. It neither sets a mode nor
renders. A private tracefs instance uses the monotonic clock. Its
filter admits a phase 25 disable only with zero clients in all three
lists and both configuration bits clear. Require the matching DRM
unregistration, an undisturbed quiet window and renewed callbacks.
Preserve rejections and inspect transitions before repeating.

Record the actual mode and GPU address. Compare MSI deltas per second
only at the observed mode. A vector can carry other GPU activity.
An idle vector does not prove autonomous retrace counting, and a DRM
sequence jump can come from elapsed-time reconstruction. No RM counter
queries or clock changes belong in this baseline.

### Silent raster qualification

Use the console procedure with `--compare` and retain the JSON in a
file. Both passes measure the same six-second quiet interval followed
by a separate four-second tail. The first pass uses normal shutoff.
The second arms selector 6 only after a clean baseline and after its
own active sample. Do not arm this selector by hand. Only the traced
last raster unsubscribe on the selected device can consume it.

On one active head with empty callback lists the C6 path reuses the
existing reserved DMA slot and line in continuous WRITE mode. A
nine-second driver timer reads the slot before disabling the binding.
The tail includes that update. An earlier registration, modeset or
core teardown cancels the experiment. Phase 27 results 1, 2 and -1
identify the initial read, timed read and cancellation. Phase 25
records the final disable, after DRM unregistration in the WRITE pass.
Require matching double reads and compare the PTIMER advance to raw
elapsed time. The two-period tolerance detects gross staleness only.
Check the quiet MSI counts independently. No event during this window
alone can establish freshness, exact cadence or the number of retraces.

In `timing`, phase 11 slot zero represents one GPU raster observation.
Fields a, b and c report device VRR enablement, head activation and
timing type. Phase 12 carries DRM frame duration in ns, count before
and after, previous, offered and stored timestamps and first-callback
status. Separate the first callback after each registration from
steady delivery. Compare positive timer differences to hardware totals
and actual DRM increments. Retain repeated or missing timestamps.
An observed pass indicates capture integrity. It does not certify
interrupt suppression, idle power or a production timing source.

### Fixed-mode comparison

Run `idle --compare PCI` in the text console. The two idle passes below
now precede a separate active control. A future sequence request keeps
callbacks running for approximately twelve seconds. Compare the GPU-wide
MSI delta with the number of callback intervals, the sum of traced
period estimates and the exact rational estimate from the endpoints.
Extra interrupts or delayed user reads can invalidate this control.
Keep the raw records on failure. These three passes never open NVML.

Optionally append `--energy` to repeat both idle arms after the control.
Keep NVML open across that pair. Read cumulative GPU energy on the display
PCI device immediately outside each six-second IRQ window. Divide the
millijoule change by the raw time between call midpoints. Reject counter
resets, windows outside the idle binding and nonzero interior GPU IRQs.
The JSON keeps energy errors separate from the first three measurements.
The calls themselves may wake the GPU and sensor update cadence is unknown.
Treat one pair as a screening measurement. Confirm small differences with
repeated, order-balanced runs and an external meter before changing policy.

Phase 11 `periods` is an estimate since the previous sample on this
API head. Zero means unknown. Check fixed progressive scanout, inactive
head VRR, unchanged binding and mode, and no intervening display updates.
The driver rejects intervals longer than 20 seconds and residuals over
1/32 of a period. The trace reader keeps the delivered DRM increment
separate. Agreement during active service cannot prove continuity while
asleep. Both endpoint methods can miss an integral slip. Never use this
estimate as a physical retrace counter.

Anchor the idle comparison at the last accepted DRM callback. A single
declined callback immediately before unsubscribe is admissible only when
the DRM count and stored timestamp remain unchanged through restart.
Include its GPU interval in the sum. Reject any decline in the active
control. Run the arithmetic checks after capture so an unexpected
comparison cannot suppress the independent energy pair.

### Semaphore activity

Repeat the stationary control with the selector zero. Phase 26 carries
the control serial, opener TGID and client type (0 user, 1 kernel) in
A, B and C. Serial numbers are module-local and can wrap. Registration
is device-wide. Other observations identify API head and hardware slot.
Result 1 registers a control, 2 refreshes only the count, 3 waits for a
swap interval, 4 releases normally, 5 accelerates by ioctl and 6 removes
one entry after acceleration. Count each control separately even when
one ordinary callback services many controls. Expect registration to
precede tracing for existing desktop clients.

An opener can pass a descriptor or exit. Check process lifetime and
identity before attributing activity. A count-only update cannot show
whether a client reads it or plans a GPU-side request. Preserve the
client's ability to make progress without a new ioctl.

### Idle work

Keep Ubuntu's core RM module. Run a stationary marker with no counter
query before repeating with probe 5. Compare the interval after phase
14 unregistration with the preceding steady interval on the same head.
No additional vblank reference, timer or RM query is needed for tracing.

* Phases 20 and 21 record queue attempts and dispatch under the worker
  lock. A is 0 for coalescible KAPI events, 1 or 2 for immediate plain
  or reference timers and 3 or 4 for the delayed equivalents. B pairs
  timers by nonzero cookie. C records interrupt context. A nonzero
  dispatch result means cancellation. Work can outnumber wakeups.
* Phase 22 identifies the callback on the dispatching thread. Layer
  codes 1 through 5 mean ordinary vblank, raster semaphore, raster
  line one, nonstall and flip completion. A raster notification carries
  hardware head in slot and observed and expected semaphore in A and B.
  It can arrive without a phase 11 timestamp. Leave unmarked work unknown.
* Phases 23, 24 and 25 report ordinary client changes, raster client
  changes and software semaphore configuration. These and source 1
  carry API head, hardware head in slot and both ordinary list lengths
  and raster list length in A, B and C. Result bits 0 and 1 indicate
  an RM callback handle and configured raster semaphore. A configuration
  record alone cannot prove hardware applied the change.

Only the NVKMS side of the RM boundary is visible. The core's private
counter increments and expiry callback remain unobserved. Never infer
expiry from a nominal 300 refreshes or from DRM unregistration.

## Session handoff

### Connector events during shutdown

A blocking detach can hold the connection lock while waiting for an
NVKMS flip. The same NVKMS event thread looks up encoders under the
mode configuration mutex. A protection worker holding that mutex while
waiting for the connection lock can prevent the flip from being delivered.
The worker now relies on the DRM iterator for connector lifetime and the
connection lock for property updates. Per-connector atomic publication
coalesces changes until the worker consumes the latest level. A modeset
or property read observes the level without clearing the pending bit.

Check both orders of publication relative to consumption with
`nucleus/cp-test.c`. On hardware, overlap protection changes with
detach and verify the flip callback can run while the worker waits.
Check the journal for timeouts and empty dequeues even on a successful
session exit. Verify HDCP enable, failure, loss, reconnect and unload
separately. This change leaves timeout recovery and flip attribution
unchanged.

### Color handoff

Run the plane table decision test with the compiler command in CI.
It checks the same decision used by the driver. Physical qualification
requires a display owner transition. Capture the receiving desktop's
gamma table and appearance before and after a dark Nucleus session.
Include plane disable followed by a detached property clear or replacement.
Check the first reattach before changing gamma or requesting a modeset.
The kernel diagnostic `reattach check discarded stale ILUT` indicates an
inherited input table with neutral properties and no color change flags.
Atomic validation can run for a test-only request. Correlate it with a
successful commit and visual inspection before drawing conclusions.

## Patch series

The upstream base is NVIDIA tag `620.85.02` at
`f6913565e860631c94879f463d0f3e0a7e7da9e2`. The twenty-nine local patches have
no upstream submission recorded.

| Commit | Contract |
| --- | --- |
| 7293bd3 | Convert NVKMS raw timestamps to monotonic time using paired clock snapshots. |
| f451e1b | Report completions before the first interrupt with monotonic software time and sequence zero. |
| cb25fd8 | Advertise immutable CRTC property `NV_NUCLEUS_VBLANK_CLOCK=1` while vblank is enabled. |
| 089c289 | Rebuild plane input and tone-mapping tables from current properties on attachment. |
| 2a0044f | Enable DRM vblank notifications by default in the Nucleus module. |
| 0ae01e9 | Trace atomic calls, layer submissions and raw NVKMS notifier observations. |
| 1a2c474 | Inspect primary slots on existing raster callbacks and the peer before replacement. |
| f2b3f0b | Move the existing vblank semaphore to line one where blanking allows and record calibration. |
| ee0b293 | Publish the latest protection level atomically and keep encoder lookup independent of the worker's modeset wait. |
| 25f85ad | Fit per-device PTIMER rate, bound projection age and report rejected conversions. |
| 0664c97 | Trace DRM timing inputs and the outcome of each vblank callback. |
| 80aa35e | Initialize DRM timing constants and trace calibration decisions and resets. |
| 08967f6 | Observe registration and the previous timestamp. Isolate CRC and RM probes. |
| d8a66ce | Bracket capture updates and sample counters across a longer idle interval. |
| 694a57f | Pair NVKMS queued work with dispatch and trace vblank clients and raster programming. |
| bdec36b | Identify vblank semaphore control openers and separate count updates from requests. |
| 9db9a69 | Bracket a temporary C6 raster WRITE and report timing and VRR state. |
| b7af75f | Estimate fixed-mode periods between traced raster writes without changing DRM counts. |
| 966cb9c | Bind accepted layer images to fresh per-slot hardware start observations. |
| b70255a | Observe live compositor CRC entries during an armed C3 capture. |
| 480c4a8 | Deliver a separate primary image event to requesting atomic clients. |
| 6f4e55e | Bound the selected RM clock interval independently of control overhead. |
| 71ebe86 | Trace the cursor channel and test one bounded GPU threshold during a CRC capture. |
| a39f92f | Sweep timer thresholds around the next primary start using an untimed control. |
| 37ad28d | Anchor thresholds to accepted starts and check expiry without an RM call. |
| e011dba | Bracket display submission and vary the ready flip's lead. |
| 3f43627 | Carry a bounded GPU threshold through atomic validation and the real flip. |
| 89fd760 | Reject asynchronous and empty requests and bound the calibration interval. |
| 32a9699 | Move the current cursor independently during a timed primary flip. |

To reproduce the kernel changes in a disposable checkout of this fork,
start at the base and cherry-pick the commits in table order. Compare
the resulting tree with `git diff --exit-code 32a9699 HEAD -- kernel-open src`.
CI checks ancestry, the aggregate patch ID and the display module boundary.
Review that ID whenever the series changes.
