"""Build the combined Rust archive and expose its C headers and system-library list to Rack."""
import hashlib
import json
import os
from pathlib import Path
import platform
import shutil
import subprocess
import sys

RUST_VERSION = "1.100.0"
INSTALLER_VERSION = "1.29.3"
INSTALLER_HASHES = {
    "x86_64-unknown-linux-gnu": "b1c8cb14e30889e7e2999e6b69e62d9e9b9ffc0f4df8180564d306d9680e6c55",
    "aarch64-unknown-linux-gnu": "9f608c142e0e38a78957d0661ba1dfaf0b6fb37184cfaa4b9a0aa57af6184282",
    "x86_64-apple-darwin": "bc107f1fb0228de7fa32413c89c1b305cea9cd256e94b01150cd054128145429",
    "aarch64-apple-darwin": "63752a1919a3a4793173ec70f8f212621a7ce38ba6a246095984482f4de20f9f",
}


def configure_rust(env, target):
    if shutil.which("rustc") and shutil.which("cargo"):
        version = subprocess.run(["rustc", "--version"], text=True, capture_output=True)
        libdir = subprocess.run(["rustc", "--print", "target-libdir", "--target", target],
                                text=True, capture_output=True)
        if (version.stdout.startswith(f"rustc {RUST_VERSION} ") and libdir.returncode == 0
                and any(Path(libdir.stdout.strip()).glob("libstd-*.rlib"))):
            return
    arch = {"arm64": "aarch64", "amd64": "x86_64"}.get(platform.machine().lower(), platform.machine().lower())
    system = {"Linux": "unknown-linux-gnu", "Darwin": "apple-darwin"}[platform.system()]
    host = f"{arch}-{system}"
    cache = Path(".rust-build-tools").resolve()
    cache.mkdir(exist_ok=True)
    env["CARGO_HOME"] = str(cache / "cargo")
    env["RUSTUP_HOME"] = str(cache / "rustup")
    env["PATH"] = str(cache / "cargo/bin") + os.pathsep + env["PATH"]
    rustup = cache / "cargo/bin/rustup"
    if not rustup.exists():
        installer = cache / "rustup-init"
        url = f"https://static.rust-lang.org/rustup/archive/{INSTALLER_VERSION}/{host}/rustup-init"
        subprocess.run(["curl", "--fail", "--location", "--silent", "--show-error",
                        "--output", str(installer), url], check=True)
        if hashlib.sha256(installer.read_bytes()).hexdigest() != INSTALLER_HASHES[host]:
            raise SystemExit("The Rust installer checksum did not match")
        installer.chmod(0o700)
        subprocess.run([str(installer), "-y", "--no-modify-path", "--profile", "minimal",
                        "--default-toolchain", RUST_VERSION], env=env, check=True)
    subprocess.run([str(rustup), "target", "add", "--toolchain", RUST_VERSION, target],
                   env=env, check=True)
    env["RUSTUP_TOOLCHAIN"] = RUST_VERSION


target, output, cc, cxx = sys.argv[1:]
root = Path(output).resolve()
root.mkdir(parents=True, exist_ok=True)
env = os.environ.copy()
configure_rust(env, target)
if target.endswith("-windows-gnu"):
    # The final DLL is linked by MinGW, using its own Win32 import libraries.
    env["WINAPI_NO_BUNDLED_LIBRARIES"] = "1"
if target.endswith("-apple-darwin"):
    minimum = "11.0" if target.startswith("aarch64") else "10.12"
    env.setdefault("MACOSX_DEPLOYMENT_TARGET", minimum)
key = target.replace("-", "_")
env.update({
    "CARGO_TARGET_DIR": str(root / "cargo"),
    f"CARGO_TARGET_{key.upper()}_LINKER": cc,
    f"CC_{key}": cc,
    f"CXX_{key}": cxx,
    "HOST_CC": "cc",
    "HOST_CXX": "c++",
})
command = ["cargo", "rustc", "--locked", "--release", "--manifest-path", "bridge/Cargo.toml",
           "--target", target, "--message-format=json", "--", "--print=native-static-libs"]
header_dir = None
link_flags = None
archive = None
with subprocess.Popen(command, env=env, text=True, stdout=subprocess.PIPE) as build:
    for line in build.stdout:
        message = json.loads(line)
        reason = message["reason"]
        if reason == "build-script-executed" and "wasmtime-c-api-impl" in message["package_id"]:
            header_dir = Path(message["out_dir"]) / "include"
        if reason == "compiler-artifact" and message["target"]["name"] == "fm1rack":
            archive = next((Path(f) for f in message["filenames"] if f.endswith(".a")), None)
        if reason == "compiler-message":
            diagnostic = message["message"]
            if diagnostic["message"].startswith("native-static-libs:"):
                link_flags = diagnostic["message"].partition(":")[2].strip()
            elif diagnostic.get("rendered"):
                print(diagnostic["rendered"], file=sys.stderr, end="")
    if build.wait():
        raise SystemExit(build.returncode)
if not archive or not header_dir or not (header_dir / "wasmtime.h").is_file() or link_flags is None:
    raise SystemExit("Rust build did not report all required link and header outputs")
shutil.copytree(header_dir, root / "include", dirs_exist_ok=True)
(root / "system-libs").write_text(link_flags + "\n")
shutil.copyfile(archive, root / "libfm1rack.a")
