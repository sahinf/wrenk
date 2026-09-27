# wrenk

Wayland client for testing output power and color management.

Color commands need `wp_color_manager_v1`.
Brightness requires output power manager v2 which requires https://lore.kernel.org/dri-devel/20260528054911.1513208-1-superm1@kernel.org/ 

## Build and install

```
meson build
ninja -C build
sudo ninja -C build install
```

Completions install system wide with the build.

## Use

```
wrenk power on|off|toggle [PATTERN] [--except PAT]
wrenk brightness PATTERN VALUE [--except PAT]
wrenk power-info [PATTERN] [--except PAT]
wrenk features
wrenk info [OUTPUT|*]
wrenk icc OUTPUT > profile.icc
wrenk run [--primaries ... --tf ... --luminances ... --max-cll ... --max-fall ... --icc ...] -- CMD
wrenk test
```

VALUE is percent. A leading sign makes it relative like `brightnessctl`. OUTPUT accepts glob patterns like `DP-*`. `--except PAT` excludes matches for the power commands.

```
wrenk power off '*' --except 'eDP-1'
wrenk brightness 'DP-*' 60
```

`features` prints what the compositor advertised. `info` prints every event the compositor sends for each output description. `icc` writes the output profile to stdout.

`run` launches CMD with a small shim. The shim tags the child surfaces with the given description.

`test` runs the conformance battery. Each invalid case opens its own connection. A protocol error ends the connection it arrived on, so sharing one would hide later results.

## License

License is MIT. See LICENSE.
