# XGDToolnext

English | [简体中文](README.md)

> XGDToolnext is an OG Xbox and Xbox 360 disc utility, capable of converting discs to and from any mainstream format. It's available as a GUI or CLI app.
>
> Repository: [hein1225/XGDToolnext](https://github.com/hein1225/XGDToolnext)
>
> This project is a **modified build** of [XGDTool](https://github.com/wiredopposite/XGDTool), based on commit `a372d7a` (`Update README.md`). Many defects of the upstream code have been fixed, and bilingual UI, file logging, graceful degradation of the online lookup and more have been added.
>
> See section 1 below for the full change list.

---

## 1. Changes on top of upstream XGDTool

### 1.1 Critical defects fixed

| # | Defect | Impact | Fix |
|---|---|---|---|
| 1 | `is_big_endian()` always returned `true` | Broken byte order in every output format: the XISO root sector was written as `0x01080000`, the ECMA119 volume size as 536936448, the OGX `title_id` was bit-flipped — the produced files were unreadable by any standard tool | Detect the low address byte at runtime |
| 2 | `GoDReader` counted **one extra SHT block** in the total sector count of multi-part images | GoD → XISO always failed with `FILE_READ` at roughly 85% (the direct cause of the reported hang) | Round up instead of down |
| 3 | `GoDWriter` read one sector past the end of the source | Out-of-bounds read at the tail | Loop condition `<=` changed to `<` |
| 4 | The `auto_format` preset **replaced the user's settings wholesale** | Selecting any automatic format silently discarded the "Offline Mode" checkbox | New `InputHelper::apply_auto_format()` restores the user's explicit settings after applying the preset |
| 5 | `XGDException::full_message_` was never assigned | Every error message was empty; GUI dialogs and logs showed nothing | Assigned in `log_error()` |
| 6 | `remove_duplicate_infos()` did `end() - 1` on an empty vector | Undefined behaviour, guaranteed crash | Early return for empty input |
| 7 | `GoDReader::populate_data_files()` matched "Data" against the **full path** | Non-data files were picked up | Match on the file name instead |
| 8 | GUI callbacks and the worker thread had **no try/catch** | Any exception caused a crash | try/catch added to the critical paths |
| 9 | `status_field_` is a `wxTextCtrl` but was called with `SetLabel()` | The wxWidgets assertion modal froze the program; to the user it looked like a crash | 8 call sites changed to `ChangeValue()` |
| 10 | `REPACK_LIST_URL` pointed at the repository root | The OGX online title lookup **always returned 404** and never worked | Changed to `Repackinator.Core/Resources/RepackList.json` |
| 11 | All curl calls had **no timeout** | Long hangs on unreachable networks | `CONNECTTIMEOUT=5s`, `TIMEOUT=20s`, follow redirects, `NOSIGNAL` |
| 12 | A failing network lookup aborted the whole conversion | A lookup timeout failed the job without producing a single byte | The online lookup is now an **independent optional step**; failures only affect file naming |
| 13 | The bottom settings area of the GUI was clipped | Some options were unreachable | `wxScrolledWindow` + default window size `1000x760` |

### 1.2 New features

- **Bilingual (Chinese / English) interface**: every label, dialog and CLI help text exists in both languages. The GUI has a "语言：中文 / English" dropdown in the bottom-right corner that switches instantly; the CLI accepts `--lang zh|en`. The choice is stored in `XGDToolnext.ini` next to the executable and reused on the next start.
- **File logging (`XGDLog`)**: writes to a file *and* to the original console/status bar, each line carrying a millisecond timestamp and a level. Files larger than 4 MB are rotated to `<path>.1`. Thread-safe. The GUI writes the log to the output directory, the CLI to the working directory; both can be redirected with `--log <path>`.
- **Proxy support for the online lookup**: the environment variable `XGDTOOL_GITHUB_PROXY` (e.g. `https://gh-proxy.org/`) is honoured for `raw.githubusercontent.com` only.
- **Performance**: extracting a 289 MB GoD image went from 563 ms to 209 ms (about 2.7×) — gated log objects (no more `ostringstream` per sector), merged consecutive sector reads, a reused read buffer, and a `deque`-based BFS queue for directories.
- **Progress bar fix**: before entering the file loop the whole directory tree was scanned, during which the progress bar stayed at 0%. Stage logs were added (`正在读取目录表` / `已索引 N 个条目，正在计算总大小` / `总大小：N 字节`) and 0% is now reported immediately before the loop starts.
- **Encoding fixes**: `/utf-8` for MSVC, `FromUTF8` throughout wxWidgets, `CP_UTF8` for the console — no more mojibake.
- **Wording fix**: the output format "Extract" is now "提取（解压出XEX）" / `Extract (unpack to XEX)`. The three XBE checkboxes keep their original names — they handle the OG Xbox `default.xbe`, which is a different thing from the Xbox 360 `.xex`.
- **Project rename**: `XGDTool` → `XGDToolnext`. The executable name, log file name, config file name, default output directory (`XGDToolnext_Output`) and the window / CLI titles were updated accordingly.

### 1.3 Verification

| Path | Result |
|---|---|
| Directory → XISO | ✓ |
| XISO → GoD | ✓ |
| GoD → extract | ✓ (byte-for-byte identical) |
| **GoD (multi-part) → XISO** | ✓ (MD5 of all 6 files identical, including a 300 MB file) |
| XISO → CSO → extract | ✓ |
| XISO → CCI → extract | ✓ |
| XISO → ZAR | ✓ |
| `--am-patch` allowed_media patch | ✓ (`0x0` → `0x40000201`) |
| `--offline` honoured | ✓ (confirmed in the log) |
| Log written to disk | ✓ (verified on Windows and Linux) |
| Progress bar advances | ✓ (41.88% → 86.77% → 100%) |

---

## 2. Features

- Supports conversion between the following formats:
    - ISO / XISO
    - Extracted files (Xex / Xbe / HDD Ready)
    - GoD / Games on Demand
    - CCI
    - CSO
    - ZAR
- Seamless conversion, e.g. you can directly extract a GoD image, convert an ISO to a ZAR archive, or an extracted directory to a CCI archive, without writing any temporary files. The only format requiring temporary files is ZAR when provided as input.
- Image scrubbing ("Partial Scrub"): gets rid of random padding and trims the output file to the shortest length possible.
- Image reauthoring ("Full Scrub"): completely rewrites the structure of the disc for the smallest possible output file.
- Image authoring: takes your extracted files and creates a new image with them.
- Multithreaded compression for CCI and CSO formats.
- Batch processing: a folder full of different game formats can be batch converted to a single format.
- Automatically finds split files when only one part is provided as an input path, assuming they're named in this format: ```name.1.extension``` ```name.2.extension```.
- Option to select your target app/machine (Xemu, Xenia, OG Xbox, Xbox 360) and let the program decide which settings to use.
- Attach XBE generation for OG Xbox.
- Online database lookup for accurate file naming (can be disabled; in this build it is **only an optional step** and a failed lookup never affects the conversion).
- Bilingual interface: the "语言：中文 / English" dropdown in the bottom-right corner switches instantly; the choice is remembered in `XGDToolnext.ini`.

## 3. Interface language

The GUI has a language dropdown in the bottom-right corner; selecting Chinese or English takes effect immediately.
The command line takes `--lang zh` or `--lang en`, and the choice is remembered as well.

> The "Extract" entry is labelled **Extract (unpack to XEX)**: an unpacked Xbox 360 game yields `default.xex`. The three XBE checkboxes elsewhere in the interface handle the **OG Xbox** `default.xbe`, which has nothing to do with XEX, so they keep their original names.

---

## 4. CLI usage

```
XGDToolnext.exe <output_format> <settings_flags> <input_path> <output_directory>
```

or on Linux

```
XGDToolnext <output_format> <settings_flags> <input_path> <output_directory>
```

Settings flags and output directory are optional.

### Output format arguments (mutually exclusive)

- ```--extract```   Extracts all files to a directory (an Xbox 360 game unpacks to `default.xex`)
- ```--xiso```      Creates an Xiso image
- ```--god```       Creates a Games on Demand image/directory structure
- ```--cci```       Creates a CCI archive (automatically split if too large for Xbox)
- ```--cso```       Creates a CSO archive (automatically split if too large for Xbox)
- ```--zar```       Creates a ZAR archive
- ```--xbe```       Generates an attach XBE file, does not convert the input file
- ```--ogxbox```    Automatically choose format and settings for use with OG Xbox
- ```--xbox360```   Automatically choose format and settings for use with Xbox 360
- ```--xemu```      Automatically choose format and settings for use with Xemu
- ```--xenia```     Automatically choose format and settings for use with Xenia

Information:

- ```--lang```      Interface language, `zh` or `en` (remembered)
- ```--list```      List contents of input file
- ```--version```   Print version information
- ```--help```      Print usage information

### Settings flags

These arguments can be stacked, though not all output formats will use them, in that case the option is ignored. If any conflicting settings are provided (e.g. full/partial scrub), the last one will be used.

- ```--partial-scrub```  Scrubs and trims the output image, random padding data is removed.
- ```--full-scrub```     Completely reauthor the resulting image, this will produce the smallest file possible.
- ```--split```          Splits the resulting XISO file if it's too large for OG Xbox.
- ```--rename```         Patches the title field of resulting XBE files to one found in the database.
- ```--attach-xbe```     Generates an attach XBE file along with the output file.
- ```--am-patch```       Patches the "Allowed Media" field in resulting XBE files.
- ```--offline```        Disables online functionality.
- ```--debug```          Enable debug logging.
- ```--quiet```          Disable all logging except for warnings and errors.
- ```--log <path>```     Write the log to the given path (default: `XGDToolnext.log` in the working directory).

---


## 5. Known limitations

1. **The GUI build does not accept command line arguments**: `ENABLE_GUI=ON` builds a WIN32 subsystem program, so `--xiso` and friends have no effect. Use the GUI itself or the CLI build.
2. **The core conversion logs are still Chinese**: format parsing and progress messages live in hundreds of places across `ImageReader` / `ImageWriter` / `ImageExtractor`; they belong to the core layer, not the interface layer, and were not bilingualised.
3. **The version number is inherited from upstream (`1.0.0`)** and was not changed.
4. **The XISO optimized tag format is unchanged**: the tag written into images is still `in!xgdt!1.0.0 (07.27.24)`; changing it would break the recognition and compatibility of older images.

---

## 6. Credits and license

- Upstream project: [wiredopposite/XGDTool](https://github.com/wiredopposite/XGDTool)
- Third-party components and their licenses: see [ATTRIBUTION.md](ATTRIBUTION.md)
- Author of this modified build: WiredOpposite
