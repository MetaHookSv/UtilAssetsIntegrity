# Studio validation update

The public `UtilAssetsIntegrityAPI_001` vtable and result layouts are unchanged. The
implementation now uses checked integer ranges and copies records only after their
extents have been checked. It no longer performs out-of-range pointer arithmetic or
scans one byte beyond fixed strings. BMP resource cleanup uses standard RAII.

Fixed: hitbox table extent, controller table's incorrect bone-count multiplier,
bone controller slots and controller input indices, texture multiplication and the full palette,
skin multiplication and zero-count bypasses, triangle count termination and vertex/
normal bounds. Additional checks cover bodypart zero divisors, bone parent cycles,
sequence groups, all animation blends (including Counter-Strike's nine-way blends),
all six RLE channels and interpolation lookahead, events, attachments and transitions.
IDST/IDSQ headers use their actual sizes; null buffers and signed-offset overflow are
rejected. Texture tables retain the SDK's `MAXSTUDIOSKINS` limit (100), with full
extent checks and skin references bounded by the actual texture count. The engine's
32-slot remap cache is not a format limit: models with 33, 34, or 99 textures are
not rejected merely for exceeding that cache capacity. Cache accesses need their
own bounds checks in the caller. The earlier 32-texture restriction was incorrect
and has been withdrawn.

Some Counter-Strike models have extra newlines after the last texture palette.
In both GoldSrc and SvEngine modes, `CheckStudioModel` accepts trailing bytes
after the declared IDST length. The declared length must cover the header and
fit in the input buffer. All model data, including the full palette and animation
lookahead, must fit within that length. IDSQ files still require an exact length.

`CheckStudioModel` ignores the sequence foot pivot fields (`numpivots` and
`pivotindex`). The HLND engine and its Counter-Strike game DLLs never read the
foot pivot table. Some custom Counter-Strike models store the event offset in
the pivot count field, so interpreting it as a count rejects otherwise usable
models. A caller that reads foot pivots must check the table bounds itself.
Sequence event counts, offsets and records are still validated.

The HLND engine and its game DLLs select attachments and body parts by index,
and associate bones with controllers through each bone's controller slots.
`CheckStudioModel` therefore ignores attachment and body part names and the
controller record's reverse bone index. It also ignores sequence group labels
and group zero's filename because group zero's animations reside in the main
model. External sequence group filenames must contain a terminator. Consumers
that use the ignored fields must validate them before use. HLND's independent
render parser also checks body part names when importing geometry.

The interface is published only through `EXPOSE_SINGLE_INTERFACE`, so callers resolve
`UTIL_ASSETS_INTEGRITY_INTERFACE_VERSION` through `CreateInterface`. Main-model-aware
sequence validation is the `CheckStudioSequenceGroup()` interface method, appended
after the existing API_001 methods so their vtable slots stay unchanged. It takes the
main model structural header and an IDSQ file together. A plain `CheckStudioModel(IDSQ)`
validates only the sequence-file header because the file alone does not describe its
sequences, bones or animation record offsets. It must not be treated as full animation
validation. All input pointers are borrowed synchronously; the DLL retains none.

At the last frame of a run, GoldSrc's animators read the first sample after its last
span with no weight (the frame is clamped to `numframes - 1`, where `s` is 0). Every
stock Half-Life group file (`scientist01.mdl`, `barney01.mdl`, ...) ends before that
sample, up to two `mstudioanimvalue_t` short. `CheckStudioSequenceGroup()` therefore
accepts that read up to `UTIL_ASSETS_INTEGRITY_SEQUENCE_GROUP_TAIL_BYTES` (4) past the
group's bytes; the samples themselves must still lie inside the file. Callers that
animate a group must keep that many zeroed bytes after it. Main models keep no such
tail and stay checked against their kept structure; the load copy below avoids the read.

## Optional load copy

`IUtilAssetsIntegrity::CheckAndNormalizeStudioModel` takes a private writable copy of a
file `CheckStudioModel` takes and repairs two defects in it. `CheckStudioModel` remains
read-only and refuses the file.

The `scientist.mdl` of Opposing Force has an animation channel (sequence `of1_a1_cpr2`,
bone `Bip02 Head`, Z rotation) whose last span has the counts `valid = 244`, `total = 0`.
GoldSrc's animators step past such a span by its samples and read unrelated data. The
load copy gives the span one sample and the remaining frames of the sequence, so it holds
the sample stored after the counts. This applies only to a span with samples but no
frames, after at least one valid span of the channel, with at most 255 frames left.
Other malformed spans are refused, also in sequence group files, which the method does
not repair.

Some custom player models end their kept structure with the last span of a channel, so
the lookahead at the sequence's last frame reads up to 4 bytes past it, into the texture
pixels that engines leave out of their cache. The load copy adds one to the frame count
of that span. The animators then hold its last value instead of reading the following
span, and as the lookahead has no weight at that frame, the animation does not change.
This applies only when all samples are inside the kept structure and the span ends on the
sequence's last frame. A span of 255 frames cannot count one more and stays refused.

A repaired copy is checked again in full, as the span may share its bytes with a record
checked before it.

## Tests

`tests/StudioModelTests.h` exercises the corrected cases through the real DLL, including
a string ending at a PAGE_NOACCESS guard page and malformed external RLE channels.
Both x86 build scripts run these regressions and the existing BMP tests against build
and installed DLLs. The smoke runner's optional third argument scans an MDL directory
and checks each sequence group file found beside a main model against it.

The corrected sources/header/tests were also migrated to HLND2T-DiligentGraphics,
where a local CMake target builds x86/x64 with the engine SDK and existing FreeImage.
That engine keeps separate Bridge resource/draw validation. Future fixes to the
shared source copies should be synchronized; platform build files remain separate.
