# SkorpioScanVerifier

A barcode scan-and-compare verification tool for the **Datalogic Skorpio X3** handheld scanner, running on **Windows CE 6 / WEC7**.

Built for SMT manufacturing workflows where operators need to verify that two barcodes on a component match (e.g. reel label vs. feeder label), with full session logging and network log export.

![Preview](preview.jpg)

## Features

- **Two-Scan Compare** — Scan two barcodes sequentially; the app highlights MATCH (green) or MISMATCH (red) with color-coded results
- **Smart Barcode Parsing** — Automatically disassembles multiple barcode formats:
  - **ANSI** — Extracts part numbers from RS/GS/US delimited data
  - **CCI M1** — `1XXXX-XX` / `2XXXX-XX` format with base ID, version, and index extraction
  - **CCI Legacy** — `XXXXX-XX-XXXX` format
  - **KPM / KR** — Customer-specific prefixed formats
  - **BETA** — LEDM/TBLC prefixed formats
  - Falls back to raw comparison for unknown formats
- **Session Tracking** — Start each session with a job name and production line selection
- **Auto-Detect Job** — Queries JUKI SMT machine network shares to detect the currently loaded program name
- **CSV Logging** — Every scan pair is logged with timestamp, parsed fields, match status, and warnings (e.g. `SAME_SOURCE` if the same reel was scanned twice)
- **Network Flush** — One-tap export of local logs to a network share with timestamped filenames, followed by local cleanup
- **Log Viewer** — Built-in color-coded list view showing scan history (green = match, red = mismatch, yellow = same-source warning, orange = manual entry)
- **Manual / Broken Code Entry** — Dialog for manually typing damaged barcodes that can't be scanned; logged separately as `MANUAL_BROKEN`
- **Audio Feedback** — Randomized pass/fail sound effects embedded as WAV resources (disabled by default)
- **Low Disk Space Protection** — Warns and prompts for network flush when device storage runs low

## Requirements

- **Hardware**: Datalogic Skorpio X3 (or compatible WEC7 device with Datalogic decode API)
- **OS**: Windows Embedded Compact 7 (Windows CE 6 also supported)
- **Build**: Visual Studio 2008 SP1 with:
  - Datalogic WEC7 SDK (ARMv4I)
  - [WEC7 ATL Update for VS2008 SP1](http://www.microsoft.com/download/en/details.aspx?id=27729)

### Additional Include Directories

The project expects these paths (adjust if your VS2008 install location differs):

```
C:\Program Files (x86)\Microsoft Visual Studio 9.0\VC\ce7\atlmfc\include
C:\Program Files (x86)\Microsoft Visual Studio 9.0\VC\ce7\include
```

Set via: Project → Properties → C/C++ → General → Additional Include Directories.

## Building

1. Open `SkorpioScanVerifier.sln` in Visual Studio 2008
2. Select the **Datalogic WEC7 SDK (ARMv4I)** platform and **Release** configuration
3. Build → Build Solution
4. Deploy `SkorpioScanVerifier.exe` to the device via ActiveSync or a network share

## Project Structure

```
SkorpioScanVerifier/
├── src/
│   ├── SkorpioScanVerifier.cpp   # WinMain entry point
│   ├── SkorpioScanVerifier.h     # App-level includes
│   ├── MainDlg.cpp               # Core application logic
│   ├── MainDlg.h                 # Dialog classes & data structures
│   ├── stdafx.cpp                # Precompiled header source
│   └── stdafx.h                  # Precompiled header (WinCE/ATL setup)
├── res/
│   ├── SkorpioScanVerifier.rc    # Dialog layouts & resource definitions
│   ├── SkorpioScanVerifier.rc2   # Non-editable resources (HI_RES_AWARE)
│   ├── resourceppc.h             # Resource IDs
│   ├── resource.h                # Auto-generated resource symbols
│   ├── SkorpioScanVerifier.ico   # Application icon
│   └── audio/                    # WAV sound effects (pass1-8, fail1-8)
├── SkorpioScanVerifier.sln       # VS2008 solution file
├── SkorpioScanVerifier.vcproj    # VS2008 project file
├── preview.jpg                   # Screenshot of the app in action
├── LICENSE                       # MIT License
├── .gitignore
└── README.md
```

## Usage

### Starting a Session

On launch, the **Start Session** dialog prompts for:
- **Job Name** — Free text identifying the current work order
- **Prod Line** — Dropdown selecting Line1 or Line2
- **Auto** button — Attempts to detect the job name from JUKI machine network shares

### Scanning Workflow

1. Scan the first barcode → displayed in the **Scan #1** box
2. Scan the second barcode → displayed in the **Scan #2** box
3. Result box turns **green** (MATCH) or **red** (MISMATCH)
4. The pair is logged to CSV and the app resets for the next pair

### Menus

**File** menu:
- **New Session** — Change job name / production line
- **View Local Log** — Opens the built-in log viewer
- **Flush Log to Network** — Copies the local CSV to `\\CCI02\CCI Data\Public\SMT Department\Scan_Logs\` and deletes the local copy
- **Exit**

**Options** menu (toggles with checkmarks):
- **Enable Sound** — Audio feedback on match/mismatch (off by default)
- **Enable Logging** — CSV logging (on by default)
- **Auto-Disassemble** — Smart barcode parsing (on by default)

### Log Format

CSV columns: `Timestamp, JobName, ProdLine, Status, Warning, Type1, Part1, Index1, Raw1, Type2, Part2, Index2, Raw2`

## Configuration

The network flush path is hardcoded to an internal UNC path. To customize for your environment, edit the `FlushLogToNetwork()` method in `src/MainDlg.cpp`:

```cpp
destPath.Format(_T("\\\\YOUR_SERVER\\Share\\Logs\\Log_%04d-%02d-%02d_%02d-%02d-%02d.csv"), ...);
```

Similarly, the auto-detect job paths in `AutoDetectJob()` reference specific JUKI machine hostnames — update these for your SMT line network topology.

## Credits

- **Author**: Corey Nguyen
- **Based on**: Datalogic DecodeTestEvent SDK sample
- **AI-assisted**: Development assisted by ChatGPT (GPT-4) and Claude (Anthropic)

## License

[MIT](LICENSE)
