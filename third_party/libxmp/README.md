# libxmp-lite

Pinned upstream libxmp 4.7.4, revision in `REVISION`. The files here are the
transitive source/header closure of upstream `LIBXMP_SRC_LIST_LITE`, copied
unchanged. `CMakeLists.txt` is the port's static-only integration. No download
is required when building or playing. MIT license: `LICENSE`.

The SSA adapter accepts XM 1.04 from bounded memory, with at most 32 channels,
256 patterns/orders and 128 instruments. Archive depackers and IT playback are
disabled. Definitions and module payloads receive independent source/compiler
and native-consumer validation; no ROM instructions or tracker scripts execute.

Source: https://github.com/libxmp/libxmp/tree/libxmp-4.7.4
