# Theft4 (GTA IV iOS) — Arabic launcher UI

Arabic for the launcher of [Theft4](https://github.com/KoreanSeats1/Theft4) (GPL-3.0).
Only the launcher text changes; the game itself is untouched. Arabization: IPA Strong.

- `tr.tsv` — English → Arabic. printf specifiers (`%@`, `%ld`, …) are wildcards, in the same order on both sides.
- `gen_table.py` — writes `src/table.h` from `tr.tsv`.
- `src/ar.c` — hook dylib (UILabel, UIButton, UIButtonConfiguration, UISegmentedControl, alerts).
- `inject.py` — adds `LC_LOAD_DYLIB @executable_path/Frameworks/Theft4-AR.dylib` to the app binary.

Build the dylib (no iOS SDK needed):

    python3 gen_table.py
    cd src
    clang -target arm64-apple-ios13.0 -ffreestanding -nostdinc -isystem "$(clang -print-resource-dir)/include" \
      -O2 -fno-stack-protector -fPIC -Wall -c ar.c -o ar.o
    ld64.lld -arch arm64 -dylib -platform_version ios 13.0 17.0 -adhoc_codesign \
      -install_name @executable_path/Frameworks/Theft4-AR.dylib -o Theft4-AR.dylib ar.o libobjc.tbd libSystem.tbd

The IPA contains no game files; players supply their own Xbox 360 GTA IV with Title Update 8.
