# HMIS

Store patient records and generate monthly HMIS 105 reports for your medical facility.

![HMIS Screenshot](./images/hmis.png)
![HMIS Register Screenshot](./images/hmis_register.png)

HMIS is meant to help aggregate OPD attendance and diagnosis data. It is not a complete
hospital management system.

If you are interested in a complete hospital system, check out
**[Eclinic HMS](https://abiiranathan.github.io/eclinichms)** or send an email to
**nabiira2by2@gmail.com**.

## Features

- Register patients with serial/IP number, sex, age range, attendance status and one or more
  diagnoses.
- **13-row Register Entry modal** for fast batch entry, with editable cells, automatic IP
  numbering, common-case defaults (Female / New Attendance YES), blank-row skipping and form
  reset after submission.
- **Experimental LLM register import**: capture the two halves of a split register with a phone
  on the same network, extract age/sex/attendance/diagnosis using OpenCode Go, map diagnoses to
  the standard HMIS 105 list, review, and import.
- Auto-generate HMIS 105 attendance and diagnosis reports for the selected month.
- View, search, edit and delete rows in the monthly register.
- View statistics and charts for attendances and diagnoses.
- Register, rename and delete diagnoses (including diagnoses not on standard HMIS 105 forms).
- Consultation report with referral tracking and DOCX export.
- Bi-annual and annual period reports.
- Antenatal care register with monthly ANC indicators and DOCX export.
- Full monthly MCH report (family planning, ANC, maternity, YCC, immunization, screening and
  narrative sections) with DOCX export.
- Use **SQLite3**, **MySQL** or **PostgreSQL** databases.
- Ready-to-use installers for Windows x64 and a Linux x64 AppImage.

## Screenshots

| Main window | Monthly register |
| --- | --- |
| ![HMIS main window](./images/hmis.png) | ![HMIS register](./images/hmis_register.png) |

## Installation

1. Download the latest installer for Windows from the
   [releases page](https://github.com/abiiranathan/hmis/releases), or the Linux archive
   containing the `.AppImage`.

### Linux installation script

Install the latest Linux x64 AppImage as `hmis` in `~/.local/bin`:

```bash
curl -fsSL https://raw.githubusercontent.com/abiiranathan/hmis/main/install.sh | bash
```

To install into a different directory (for example `/usr/local/bin`), pass it as an argument:

```bash
curl -fsSL https://raw.githubusercontent.com/abiiranathan/hmis/main/install.sh | bash -s -- /usr/local/bin
```

Installing into a system directory such as `/usr/local/bin` may require `sudo`.

You can also set `INSTALL_DIR` instead of passing an argument. The script downloads the latest
`HMIS_<version>_Linux_x64.tar.gz` release, extracts the AppImage, and installs it as `hmis`. It
also installs an **HMIS** desktop entry and icon so the app appears in your application launcher.
You can inspect the script before running it at `install.sh` in the repository root.

## Dependencies

### Runtime

- Qt 6 with Core, Widgets, SQL, Charts and Network modules.
- The Linux AppImage requires `libfuse2`:

```bash
sudo apt install libfuse2
```

On Arch Linux:

```bash
sudo pacman -S fuse2
```

### Building from source

- CMake 3.30 or newer
- A C++20 compiler (GCC 10+, Clang 10+, or MSVC)
- Qt 6 development packages (Core, Widgets, Sql, Charts, Network)
- Optional: SQLite, PostgreSQL or MySQL Qt SQL driver plugin for your chosen database

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
cmake --build build --parallel
./build/HMIS
```

On Windows the repository also includes `Icon.rc` and `installer.nsi` for building the NSIS
installer.

## Usage

### HMIS 105 report tab

1. Select the report month using the month navigation controls at the top of the form.
2. Register one patient at a time from the sidebar:
   - Age category
   - Sex
   - New attendance (`YES` for new attendance, `NO` for re-attendance)
   - One or more diagnoses (double-click to add/remove)
   - IP number (optional, auto-incremented after saving)
3. The attendance and diagnosis tables and report views refresh for the selected month.
4. Use **View Register** to open the monthly register table. Double-click cells to edit values
   directly, or select a row and click **DELETE SELECTED**.

### Register Entry (13 rows)

Select **Register Entry** from the toolbar to open the batch-entry modal:

- Enter up to 13 rows using the editable Age Category, Sex, Attendance and Diagnosis fields.
- **Sex** defaults to **Female** and **Attendance** defaults to **YES** (new attendance); change
  per row when needed.
- The **IP Number** column updates automatically as rows are filled, starting from **Starting
  IP** (pre-filled from the database for the selected month).
- Blank rows are ignored — they do not display an IP number and are not submitted.
- Diagnosis fields support standard-diagnosis autocomplete and map free-text names through
  `diagnosis_aliases.tsv` and fuzzy matching on submit.
- Click **Submit Rows** to validate and save filled rows. After submitting, the form clears and
  the next starting IP is prepared for the next batch. The modal stays open for more entry.
- **Clear Rows** clears the form without saving.

### Experimental LLM register import

The import dialog sends the register photos to the **OpenCode Go** OpenAI-compatible vision API.
By default it uses model `gpt-5.6-luna`; the endpoint, model, API key and reasoning effort can be
changed from **LLM Settings…** inside the import dialog, or through environment variables:

| Variable | Default | Purpose |
| --- | --- | --- |
| `HMIS_LLM_API_URL` | `https://opencode.ai/inference/go/v1/chat/completions` | OpenAI-compatible chat completions endpoint |
| `HMIS_LLM_MODEL` | `gpt-5.6-luna` | Vision-capable model ID |
| `HMIS_LLM_REASONING_EFFORT` | `none` | Reasoning effort; `none` is cheapest |
| `HMIS_LLM_API_KEY` | OpenCode CLI login / `OPENCODE_API_KEY` | API key override |

The API key is resolved in this order: **LLM Settings…**, `HMIS_LLM_API_KEY`,
`OPENCODE_API_KEY`, `OPENCODE_GO_API_KEY`, then an existing OpenCode CLI credential database
(`~/.local/share/opencode/opencode.db`).

From **Menu → Import Register (OCR)…** or the toolbar button:

1. Choose a left/single photo and an optional right photo, or click **Capture from Phone…**.
2. For phone capture, connect the phone to the same Wi-Fi network and open the displayed URL or
   scan the QR code. The embedded capture server uses fixed port **45337**, so a firewall rule
   only needs to be allowed once.
3. Click **Process Photos**. Photos are automatically oriented using EXIF data and resized so
   the longest side is at most **1280 px** before upload to limit token cost.
4. Review the extracted rows in the table (Age Category, Sex, Attendance, Diagnosis). Rows are
   flagged for review when a field is missing; untick rows you do not want to import.
5. Click **Import Selected Rows**. IP numbers are assigned sequentially starting from the
   **Starting IP** field.

Diagnosis mapping uses the LLM's chosen standard diagnoses plus `diagnosis_aliases.tsv` and fuzzy
matching against `diagnoses.txt`; unmatched diagnoses are left empty and flagged rather than
guessed.

> **Privacy note:** register photos are sent to the configured API and may contain patient data.
> Only use an endpoint approved for the data you are handling. As a default, the OpenCode Go
> endpoint requires an API key with access to the selected model.

### Diagnoses and reports

- **Diagnoses → View Diagnoses** allows renaming or deleting diagnoses; changes are propagated to
  existing HMIS rows.
- **Diagnoses → Register New Diagnosis** adds a diagnosis without restarting the app.
- The **Consultation Report**, **Bi-Annual Report**, **Annual Report**, **Antenatal Care** and
  **MCH Report** tabs provide monthly and aggregate reporting with DOCX export where applicable.
- The monthly register view includes attendance and diagnosis charts.

## Database configuration

HMIS supports three database drivers.

### SQLite3

SQLite3 is the default driver. A database called `hmis.sqlite3` is created in the HOME
directory. The file name is not customizable.

### PostgreSQL

Set the connection environment variables:

```txt
PGDATABASE=hmis            # Database name to connect to
PGUSER=postgres_user       # Database user
PGPASSWORD=password        # Database password
PGHOST=127.0.0.1           # Default can be skipped
PGPORT=5432                # Default can be skipped
HMIS_DB_DRIVER=postgresql  # Must be set to use PostgreSQL
```

### MySQL

Set the connection environment variables:

```txt
MYSQL_DATABASE=hmis        # Database name to connect to
MYSQL_HOST=127.0.0.1       # Default can be skipped
MYSQL_USER=hmis_user       # Database user
MYSQL_PASSWORD=password    # Database password
MYSQL_PORT=3306            # Default can be skipped
HMIS_DB_DRIVER=mysql       # Must be set to use MySQL
```

On Windows you can set these variables in the system/user environment settings before launching
HMIS.

## Development

Build with warnings enabled and keep new code formatted:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
cmake --build build --parallel
clang-format -i path/to/changed.cpp path/to/changed.hpp
clang-tidy -p build path/to/changed.cpp
```

- `diagnoses.txt` contains the standard diagnosis list bundled into the application resources.
- `diagnosis_aliases.tsv` maps common free-text diagnosis names to standard HMIS 105 entries.
- `third_party/qrcodegen/` contains the bundled QR code generator used by the phone capture flow.
- Capture server port: `45337` (`registercaptureserver.cpp`).

## Roadmap / known limitations

- Integrated HAART register and reports.
- User authentication and role-based access control.
- LLM import accuracy depends on photo quality and the selected vision model; always review the
  extracted table before importing.
- Register import sends photos to the configured external API; offline OCR is not provided.
- This software aggregates OPD attendance and diagnosis data only; it is not a full hospital
  management system.

---

Feel free to submit pull requests and file bugs.

<center style="display: flex; gap: 1rem;">
Technology: Qt6

|

Language: C++
</center>
