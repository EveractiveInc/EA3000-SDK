# Prebuilt proprietary static library

The public SDK links this archive from the hello examples and from customer apps via
`cmake/Ea3000SdkImported.cmake`:

- `libsoc_ea3000.a` — EA3000 chip / WRX façade

It is built for Cortex-M0+ with the SDK ARM toolchain
(`cmake/Ea3000ArmToolchain.cmake`) and shipped as a proprietary precompiled
library (symbols limited to the public `ea3000::` façade).

The Evernet MAC is not part of the 1.0 SDK.

Rebuild examples with:

```bash
./scripts/build_examples.sh
```
