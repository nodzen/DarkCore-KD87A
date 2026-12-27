# Contributing

Target fixes to one reproducible behaviour. Include the board revision, observed symptom and an offline regression where possible. Do not attach vendor images, captures containing identifiers, keyboard input, `.field` or `.usb` files. Keep device access out of tests. Do not loosen compatibility checks, lower sensor timing bounds or suppress fault telemetry to make tests pass.

Run [the build and tests](docs/Build.md) from a clean directory. For interrupt-path changes report compiler version, core ID, period, start and setup ticks, timing assumptions and separate physical evidence. Use the existing C formatting and keep included implementation headers in order. Changes are contributed under GPL-3.0-only.
