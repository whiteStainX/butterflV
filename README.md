# butterflV

butterflV is a work-in-progress VCV Rack plugin collection for sound-design modules with a visual-first identity.

The name comes from "butterfly": the lower half of `y` is cut into `v`, then amplified into `V`. Pronounce it closer to "butterfla" with a wide open final sound.

## Modules

- **Flutter Scope**: a two-channel polyphonic oscilloscope with pass-through outputs.

## Development

This project builds against the VCV Rack SDK.

```sh
export RACK_DIR=/absolute/path/to/Rack-SDK
make
make dist
make install
```

For local test installs, copy `.env.example` to `.env`, set your Rack SDK path, then run:

```sh
scripts/build-test.sh
```

The script builds a `.vcvplugin` package and installs it into Rack's user plugin folder.
