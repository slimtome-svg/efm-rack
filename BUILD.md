The VCV Library candidate builds the FM-1 emulator and the Wasmtime C API together from source. The Wasmtime dependency lock uses the versions from the 50.0.0 release. The build uses CMake, Python 3, and Rust 1.100.0. When the matching Rust compiler and target are unavailable, the build downloads a checksum-verified installer and keeps the toolchain in this source directory.

From the VCV Rack Plugin Toolchain directory, run the following after preparing its compilers and Rack SDKs.

```sh
make plugin-build PLUGIN_DIR=/absolute/path/to/FM1Rack
```

Each host patch is relative to its engine source tree. The package catalog and engine_info.hpp identify upstream releases and their authors. Tim Cox’s four app sources are included. Host adaptations are for the Rack emulator.

The standalone browser regression test uses the Rack SDK and the compiled Rust archive.
It expects a folder containing the seven exact imported packages named as listed in the
README, each with the .fwsc extension. The executable uses the SDK's libRack.dylib.

```sh
c++ -std=c++11 -I "$RACK_DIR/include" -I "$RACK_DIR/dep/include" \
  tests/experimental_browse.cpp bridge/target/release/libfm1rack.a \
  -L "$RACK_DIR" -lRack -o experimental_browse
DYLD_LIBRARY_PATH="$RACK_DIR" ./experimental_browse "/path/to/Firmwares"
```

To compare the Baud Girl browser names with the firmware's own stored-preset
readback before and after restoring saved user names, run the firmware fixture test.

```sh
FM1_BAUD_TEST_PACKAGE="/path/to/Baud Girl FM-1+VA 102.fwsc" \
  cargo test --release --manifest-path bridge/Cargo.toml baud_names_match -- --ignored
```

The factory-bank integration test also requires the separate Device Manager
preset download described in the README. Use it only as a local fixture.

```sh
FM1_BAUD_TEST_PACKAGE="/path/to/Baud Girl FM-1+VA 102.fwsc" \
FM1_BAUD_TEST_BANK="/path/to/fm1-factory-presets.syx" \
  cargo test --release --manifest-path bridge/Cargo.toml baud_factory_import -- --ignored
```

The April sample test verifies the live directory and uploads short test tones
through April's editor protocol to check selection and saved flash restoration.

```sh
FM1_APRIL_TEST_PACKAGE="/path/to/April OS Beta 1.1.fwsc" \
  cargo test --release --manifest-path bridge/Cargo.toml april_factory_and_user_samples -- --ignored
```

The panel shortcut regression test opens the 50 bundled packages and the
seven exact imported packages. Run it with the bundled package directory
(which contains Firmwares and res) and the imported firmware directory.

```sh
c++ -std=c++11 -I "$RACK_DIR/include" -I "$RACK_DIR/dep/include" \
  tests/engine_shortcuts.cpp bridge/target/release/libfm1rack.a \
  -L "$RACK_DIR" -lRack -o engine_shortcuts
DYLD_LIBRARY_PATH="$RACK_DIR" ./engine_shortcuts "/path/to/FM1Rack" "/path/to/Imported"
```
