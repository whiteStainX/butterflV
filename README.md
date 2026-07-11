<p align="center">
  <img src="V/logo_bg.png" alt="butterflV logo" width="180">
</p>

# butterflV

butterflV is a work-in-progress VCV Rack plugin collection for sound-design modules with a visual-first identity.

## Modules

- **V Scope**: a two-channel polyphonic oscilloscope with pass-through outputs.

## Name

The name starts from `butterfly`: the lower half of `y` is removed into `v`, then amplified into `V`.

Pronunciation target: `/ˈbʌtərˌfla/`, ending with an open `ah` sound.

![butterflV name construction](V/name.png)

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
scripts/install-local.sh
```

The script builds a `.vcvplugin` package and installs it into Rack's user plugin folder.

To build a package without installing it locally:

```sh
scripts/build-dist.sh
```
