# Building Osmoser

Clone beside SynthLib:

```
git clone --recurse-submodules https://github.com/chrispurusha/SynthLib.git
git clone https://github.com/chrispurusha/Osmoser.git
```

`./do-build` builds a universal Release app and installs it in `/Applications` (`--no-install` builds only; it will not
replace a running copy). Or open `Osmoser.xcodeproj` and build; either runs `../SynthLib/do-build` first. The probe needs only the Xcode command
line tools:

```
./tools/do-tools
./build/osmose_probe list
```

After editing source files, run `./do-uncrustify` (`brew install uncrustify`).

**Windows** is cross-built on the Mac with [llvm-mingw](https://github.com/mstorsjo/llvm-mingw) in
`~/Developer/llvm-mingw`: `tools/do-windows` builds `build/windows-x86_64/Osmoser.exe` and
`build/windows-aarch64/Osmoser.exe`, each one self-contained file. See [Docs/windows.md](windows.md).

**Linux** (x86_64 and aarch64) is cross-built on the Mac with zig: `../SynthLib/tools/do-linux-app .` builds
`build-linux-<arch>/Osmoser`. See [SynthLib's build notes](https://github.com/chrispurusha/SynthLib/blob/main/Docs/build.md),
"Linux". Not tried with a real instrument there yet.

## The probe

`tools/osmose_probe` is a command line tool that lists MIDI ports, watches and decodes what the instrument sends, and asks for its configuration and preset names. It only reads.

## Releases

```
./do-release 0.1.0-beta.1   # the first one: no tag to bump from yet
./do-release beta           # after that: the next beta from the newest V* tag (patch, minor, major, final too)
```

A clean universal (arm64 + x86_64) Release build, ad-hoc signed, in a `.dmg` on the Desktop with a
`Read Me First.txt` on clearing the quarantine flag (the app is not notarized). The script prints the `git tag`
commands; it never tags or pushes. It then runs `./do-release-windows` at the same version, which writes
`Osmoser-<version>-windows.zip` beside the `.dmg` (x64 and arm64; `OSMOSER_RELEASE_SKIP_WINDOWS=1` leaves it out),
and `./do-release-linux`, which writes `Osmoser-<version>-linux.tar.gz` (x86_64 and aarch64, experimental;
`OSMOSER_RELEASE_SKIP_LINUX=1` leaves it out).
