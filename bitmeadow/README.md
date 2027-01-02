# Bitmeadow NVIDIA display qualification

This branch targets the open 620.85.02 stack on Ubuntu 26.10, x86-64,
7.3.0 generic kernels. The candidate pairs nvidia-modeset and nvidia-drm.
Ubuntu owns the other modules, firmware, userspace and both stock DKMS installations.
Keep a distinct, bootable stock kernel until physical qualification completes.

## Display modules

Package `620.85.02.bitmeadow30` pairs the modules through the
`-bitmeadow-primary` KAPI revision. The compositor owns scheduling. The
driver supplies calibrated vblank timestamps, optional primary image
events and a bounded earliest presentation time. It also handles
position-only cursor motion, connector protection and plane color handoff.

This package renames the interface of `620.85.02.nucleus29` and changes no
behavior: the CRTC properties, the KAPI revision, the overlay directory
`updates/bitmeadow` and its depmod rule carry the new name. A compositor
that looks for the earlier property names finds no timing extension here.
On a machine that selects an earlier pair, [roll back](#recover) with that
revision's own tool before rehearsing or staging this one.

The [previous pair](https://github.com/bitmeadowhq/open-gpu-kernel-modules/tree/469f781b530e3f9c6e5e4b4d05105e4b8e286d48/nucleus)
is the control for registration after idle. Keep that build for the
comparison. Its four timing properties cannot establish independent
motion during a pending primary.

The [last instrumented pair](https://github.com/bitmeadowhq/open-gpu-kernel-modules/tree/5d5c79932242ad72006c28b0984aacd0a51b950c/nucleus)
is `620.85.02.nucleus26`. That revision preserves the experiments and
their instructions. Use its own tools to verify that pair. See the
[measurement record](https://github.com/bitmeadowhq/bitmeadow/blob/a826a61b6f6701d0092119d89426cd4917230678/docs/graphics/native-render-qualification.md#nvidia-display-baseline)
for the matching fixtures and analysis. Results from that build do
not qualify the new modules.

[Build and rehearse](#build-and-rehearse) before [staging](#stage-one-boot-target).
Check [recovery](#recover) and both loaded build IDs. Repeat the
[physical checks](https://github.com/bitmeadowhq/bitmeadow/blob/main/docs/desktop/compositor/compositor-hardware-qualification.md#driver-qualification)
before admitting a new pair. Record kernel, firmware, mode and driver
revisions with each result.

## Build and rehearse

Install the matching Ubuntu open NVIDIA DKMS package, headers for both
kernels, build-essential, git, dkms, libelf-dev, kmod, zstd, openssl,
initramfs-tools-core, mokutil and Python 3. Run as an ordinary user from
the checkout root. Choose an installed stock recovery kernel distinct
from the target. Check that you can reach its GRUB entry.

```bash
target=7.3.0-27-generic
recovery=7.3.0-15-generic
bitmeadow/build "$target"
```

The target need not be running. Build, rehearse and stage read and write
only the target's own files, so a kernel that an update just installed can
receive its pair before its first boot, with the running kernel as the
proven recovery. Roll the running kernel back to stock first: a recovery
that selects an overlay is refused. Only `verify` requires the target to
be running.

Use the exact path and digest printed for the new candidate. The digest
identifies the reviewed unsigned bytes. Verify the checkout before using
the privileged command. A digest alone cannot establish trust in a build.

```bash
build=/absolute/path/to/build.directory
modeset=replace_with_modeset_sha256
drm=replace_with_drm_sha256
python3 -I bitmeadow/driver rehearse --kernel "$target" --recovery "$recovery" --build "$build" --sha256 "$modeset" "$drm"
```

Each build under `bitmeadow/out/` contains a reproducible source tarball and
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
`updates/bitmeadow/` with matching rules under `/etc/depmod.d`,
and regenerates that kernel's module indexes. Loaded modules remain active.
The overlay persists until rollback, even when vblank is disabled.

```bash
sudo /usr/bin/python3 -I bitmeadow/driver stage --kernel "$target" --recovery "$recovery" --build "$build" --sha256 "$modeset" "$drm"
```

When a signed Bitmeadow overlay is already selected, use `replace` in place
of `stage` after rehearsing the new build. It swaps the module directory
atomically and restores the previous layout if indexing or selection
checks fail. The rule and indexes are separate writes. Keep package
management and reboot outside this operation.
After success, rollback still returns to stock. Retain the previous
unsigned build and digest to reproduce a comparison.

Save work and boot the target normally. The Bitmeadow module enables
vblank by default. Leave GRUB and system modprobe configuration unchanged
so the stock recovery kernel keeps its own defaults. To test disabled
vblank, add `nvidia-drm.vblank=0` to the target's command line for one
boot. This pair then exposes no Bitmeadow CRTC properties. Check for
[completion-only feedback](https://github.com/bitmeadowhq/bitmeadow/blob/main/docs/desktop/compositor/compositor-hardware-qualification.md#display-driver-admission)
and GPU color conversion. This exercises the compositor fallback only.
Use the unmodified DKMS pair to qualify stock scanout.

After a normal boot, verify the loaded module from the checkout using
the original target and recovery releases.

```bash
python3 -I bitmeadow/driver verify --kernel "$target" --recovery "$recovery"
```

Verify checks module selection, build ID, versions and vblank enablement.
Keep the build ID check even when DRM source versions match. Changes to
the shared observation layout can change the import CRC and both binaries
without changing DRM's reported source version.
Check CRTC capability and physical presentation separately. Use the same
compositor revision for both driver runs. Record mode, clock
policy, load, timestamp residuals, zero sequences, counter continuity and
color state across handoff before changing scheduling. A successful boot
alone leaves those questions open.

## Recover

If the target fails, choose the recovery kernel in GRUB without editing
its command line. Run rollback from either kernel with the **original**
target and recovery arguments. Reboot the target to load stock again.

```bash
sudo /usr/bin/python3 -I bitmeadow/driver rollback --kernel "$target" --recovery "$recovery"
```

Roll back before NVIDIA package changes, kernel removal or rebuilding the
initramfs. If an initramfs has since absorbed the overlay, regenerate that
image after restoring stock selection and inspect it before booting. Each
new ABI needs its own build and qualification.

## Image event contract

With immutable CRTC property `NV_BITMEADOW_IMAGE_ABI=1`, set the transient
atomic boolean `NV_BITMEADOW_OBSERVE` on a commit with a flip event and a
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
alone. Check projected times against independent image evidence.

Exercise fixed progressive 3840×2160 at 120 Hz with a single primary.
Expect an unsupported result at modeset, on overlay transitions and
under VRR. Check last-frame idle, detach with outstanding work, file
close, reattach, reservation failure and simultaneous requests from
independent devices.

The KAPI flip carries the reserved watch for each requested primary.
A slot must have a stable finished baseline and a successful apply.
The first fresh BEGUN consumes the watch. A fresh FINISHED without
a start leaves the ticket to time out. Reusing the opposite slot
preserves the watch. Reuse of the same slot, disable, reset, revoke
or cancellation clears it under the same lock as the raster reader.

## Clock conversion

### RM sample interval

The CPU PLATFORM_API path in [RM](../src/nvidia/src/kernel/gpu/subdevice/subdevice_ctrl_timer_kernel.c)
returns one GPU read bracketed by the closest two of four consecutive
raw CPU timestamps. It reports their integer midpoint rounded down.
For an outer query from B to A with returned midpoint M, the selected
interval width cannot exceed the smallest of `floor((A-B)/3)`,
`2*(M-B)+1` and `2*(A-M)`. Round half this bound up for the radius.
The first bound follows from the three adjacent intervals. The others
bound each half using the position of the midpoint. The actual interval
may be shorter.

Verify those semantics and the [raw clock source](../src/nvidia/arch/nvalloc/unix/src/os.c)
before changing RM versions. This applies only to local CPU correlation.
Reject unbracketed samples, outer calls lasting 100 ms or longer and
selected interval bounds over 100 µs.

### Raster clock qualification

Each device anchors raw CPU time to the latest accepted RM pair. Fit the
rate over at least two seconds. Closely spaced modesets update the anchor
while retaining a separate baseline. The active refresh timer requests
two seconds during acquisition and ten seconds while tracking. Releasing
the core channel clears history, including on suspend. Timer regressions,
inconsistent rates or more than 30 seconds since the baseline restart
acquisition. Failed queries and rejected [clock intervals](#rm-sample-interval)
clear the fit.

The maximum skew is 500 ppm plus sample
uncertainty. The projected error includes the current anchor radius,
the two fit radii scaled by distance, 5 ppm of assumed residual drift
and rounding. It excludes line timing and panel response. It cannot
prove a bound on unobserved clock changes. Reject errors above 250 µs,
anchors older than 12 seconds, triggers over 100 ms from the read and
future triggers. A first active line after the read is legitimate.
Only tracking supplies a hardware timestamp. All other states return
zero for DRM software estimation. No new precision claim is exported.

### Registration after idle

The first flip reference can queue callback registration. Registration
of the first callback on a head makes a synchronous display update under
the NVKMS lock. In a nonblocking observed flip on one active fixed head
without a modeset, try the worker's queue mutex before apply. Let a new
registration run after apply, including on error. An existing callback
or busy worker keeps its ordinary ordering. The interrupt and completion
paths take no queue mutex. No reference lifetime, idle timeout or
software timestamp rule changes.

Repeat the [drag after idle](https://github.com/bitmeadowhq/bitmeadow/blob/9efcfa67bd546c6f82483d1a1f11634ef1415972/docs/graphics/native-render-qualification.md#vblank-registration-after-idle)
on both pairs. Check both wake directions, time asleep during commit,
first image, rejected clock fits and reacquisition. Verify disable,
detach, interrupted registration, failed apply and multi-head modesets.
Check the kernel log for lock warnings and lost completions. Keep the
new pair unqualified until it passes on hardware.

### DRM vblank accounting

The atomic commit computes DRM timing constants from the adjusted mode
after state swap and before applying the new configuration. Compare
counts across idle, repeated timers and handoffs. Separate software
fallback, accepted hardware time and unchanged stored time. A callback
count alone cannot establish the physical count.

Keep the baseline free of counter queries. NVKMS increments
`vblankCount` on callback dispatch in `nvkms-modeset.c`. RM's
`dispcmnCtrlCmdSystemGetVblankCounter_IMPL` in
`disp_common_kern_ctrl_minimal.c` can register a persistent callback
and renew its timeout, even when reading the GSP shared count. Its
contract leaves the value undefined while vblank is inactive. Qualify
any passive source across interrupt disable, wrap and reset before
exposing a DRM counter hook.

## Timed flips and cursor motion

The transient CRTC property `NV_BITMEADOW_EARLIEST_PTIMER` takes an
absolute 64-bit GPU timestamp in the image event's raster domain.
Zero is untimed. Validation requires a single changed fixed primary
on the measured mode. The entire projected interval must be in the
future and within 9 ms. If submission stalls after validation, keep
the original threshold. A threshold bounds eligibility without promising
a particular refresh.

Check requests on either side of a refresh boundary against untimed
controls. Verify test-only behavior, rejection of unsupported layouts,
readback of zero and the next untimed frame. Match each image event
to its own cookie. Test expired and uncertain requests separately.

Immutable CRTC property `NV_BITMEADOW_TIMED_CURSOR_ABI=1` declares the
following operation when the controller has a cursor plane and the
timing properties. A compositor still qualifies the device and mode
before using it. Absence leaves the ordinary serialized cursor path.

During one pending timed primary flip, a nonblocking update can move
the existing cursor without requesting an event or an out-fence. Keep
the same cursor framebuffer, geometry and composition. Verify that a
cursor image change, a second primary or an event request still gets
busy. Check the pending flip completes exactly once. Independent
scanout evidence must show the new position with the old primary
before claiming the pointer moved ahead of the flip.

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
`bitmeadow/cp-test.c`. On hardware, overlap protection changes with
detach and verify the flip callback can run while the worker waits.
Check the journal for timeouts and empty dequeues even on a successful
session exit. Verify HDCP enable, failure, loss, reconnect and unload
separately. This change leaves timeout recovery and flip attribution
unchanged.

### Color handoff

Run the plane table decision test with the compiler command in CI.
It checks the same decision used by the driver. Physical qualification
requires a display owner transition. Capture the receiving desktop's
gamma table and appearance before and after a dark Bitmeadow session.
Include plane disable followed by a detached property clear or replacement.
Check the first reattach before changing gamma or requesting a modeset.
The kernel diagnostic `reattach check discarded stale ILUT` indicates an
inherited input table with neutral properties and no color change flags.
Atomic validation can run for a test-only request. Correlate it with a
successful commit and visual inspection before drawing conclusions.

## Patch series

Review `git diff 620.85.02..HEAD -- kernel-open src` against NVIDIA's
`f6913565e`. The [workflow](../.github/workflows/bitmeadow.yml) checks
the allowed paths, stable patch ID and matching KAPI headers. It runs
the six focused C tests, builds the full stack and compares two isolated
display builds byte for byte. Advance the package suffix together in
[`build`](build) and [`dkms.conf`](dkms.conf) for each new build.
