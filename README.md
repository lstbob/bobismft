# ohbobismft — terminal meal planner

ohbobismft is a command-line meal planner. A plan covers a day or a week.
Each day has four meal slots: Breakfast, Lunch, Dinner, and Snack. Each meal has a name and up to 5 ingredients.
The app has an interactive terminal user interface (TUI) viewer.

## Requirements

- A C11 compiler. The project builds with GCC 14.
- GNU Make.
- Linux. The app uses `termios`, `poll`, and `ioctl`.
- An editor for the meal plan text. See [Editor](#editor).

## Build and install

1. Clone the repository and go to its directory.

   ```sh
   git clone https://github.com/lstbob/bobismft.git
   cd bobismft
   ```

2. Build the binary.

   ```sh
   make
   ```

3. Install the binary to `~/.local/bin`. The default value of `PREFIX` is `~/.local`.

   ```sh
   make install
   ```

4. Optional. Install the binary system-wide.

   Caution: The system-wide install needs `sudo` privileges.

   ```sh
   make install PREFIX=/usr/local   # system-wide; needs sudo
   ```

### Add the binary to PATH

Make sure that `~/.local/bin` is in `PATH`. Add this line to `~/.zshrc` or `~/.bashrc`:

```sh
export PATH="$HOME/.local/bin:$PATH"
```

Run this command to check the installation:

```sh
ohbobismft --version
```

Run `make uninstall` to remove the binary.

## Usage

### Plan meals

```sh
ohbobismft nmp
```

The app asks for a date. The default date is tomorrow.

For each day, the app opens your editor with a template.

If a meal plan exists, the app shows it first. The editor then starts with that plan.

If the saved file is damaged, the app prints this warning. The editor then starts from the empty template:

```text
warning: the saved meal plan for <date> is damaged and cannot be shown
```

Use these flags to choose the days:

| Flag | Scope |
|---|---|
| (none) | One day. The app asks for the date. |
| `-d DATE` | Date of the meal plan. See [Date formats](#date-formats). |
| `-w` | Seven days, starting today. The app plans one day after another. |

```sh
ohbobismft nmp                  # one day; the app asks for the date
ohbobismft nmp -d 2026-06-17    # one day; the date is set in the command
ohbobismft nmp -w               # seven days, starting today
```

#### Editor format

Write each meal in the editor with this format:

```
# Breakfast
Oatmeal
- oats
- milk
- banana

# Dinner
Lentil soup
- lentils
- carrots
```

Follow these rules:

- A line `# <Slot>` starts a section. The slot is `Breakfast`, `Lunch`, `Dinner`, or `Snack`.
- The next non-empty line is the meal name. The name can be 63 bytes at most.
- Lines that start with `- ` or `* ` are ingredients. A meal can have 5 ingredients at most. Each ingredient can be 47 bytes at most.
- A blank line ends the section.
- Other lines that start with `#` are comments.

Save and quit to confirm.

If you enter no meal, the app saves nothing and prints this message:

```text
No meals entered — nothing to save.
```

### View meal plans

Start the viewer with either command:

```sh
ohbobismft
ohbobismft smp
```

Start the viewer at a specific date:

```sh
ohbobismft smp -d 2026-06-17
```

The viewer starts in the daily view. The views are daily, weekly, and monthly.

Use these keys in the viewer:

| Key | Action |
|---|---|
| `i` | Next view |
| `n` | Next period (day, week, or month) |
| `N` | Previous period (day, week, or month) |
| `←` / `→` | Previous or next day (daily view) or week (weekly view) |
| `e` | Open the editor for a date. The app asks for the date. The default is the date of the viewer. |
| `q` or `Esc` | Quit |

`Ctrl+C` also restores the terminal.

The viewer needs an interactive terminal. If stdin is not a terminal, the app prints `error: the viewer needs an interactive terminal` and exits with code 1.

### Date formats

Use one of these formats for `-d` and for the date prompt:

- `2026-06-17`
- `June 17, 2026`
- `17 Jun 2026`
- `today`
- `tomorrow`
- `next monday` (any weekday, full or 3-letter name, for example `next mon`)

Follow these rules:

- The year must be from 2020 to 2099.
- Text after the date makes the date invalid.
- If the `-d` value is invalid, the app prints `error: could not parse date '<value>'` and exits with code 1.

### Exit codes

| Code | Meaning |
|---|---|
| 0 | Success, or nothing entered on purpose |
| 1 | Error: invalid date, editor failure, save failure, or no terminal |

## Configuration

### Editor

The app uses the first of these that is set or found:

1. `$VISUAL`
2. `$EDITOR`
3. `nvim` or `vim` from `PATH`
4. `vi`

The editor value can have arguments. For example:

```sh
export EDITOR="code --wait"
```

The app writes the meal plan text to a temporary file. The app uses `$TMPDIR` only when it is an absolute path. Otherwise the app uses `/tmp`. The file has mode 0600. The app deletes the file after the editor closes. The text can be 1 MiB at most.

### Data directory

The app uses the first of these paths that applies:

1. `BOBISMFT_DATA_DIR`, if set.
2. `$XDG_DATA_HOME/bobismft`, if `XDG_DATA_HOME` is an absolute path. The XDG Base Directory specification (XDG) defines this location.
3. `~/.local/share/bobismft`.

The app creates missing directories with mode 0700. The app refuses a data directory that another user owns. The `--help` text prints the data directory on its last line.

### Migration from version 0.1.0

Version 0.1.0 had a bug: it saved every meal plan to one file, `data/0000-00-00.ohb`. The date of that file is not valid, so version 0.2.0 cannot load it. You cannot move these plans. Enter them again with `ohbobismft nmp`.

## Security

The app treats every file in the data directory as untrusted input.

- Files are written atomically. The app writes a temporary file with mode 0600, calls `fsync`, and then renames the file. A crash does not leave a half-written meal plan.
- New files have mode 0600. The data directory has mode 0700.
- The loader does not follow symbolic links (`O_NOFOLLOW`). It accepts only regular files. It rejects files larger than 1254 bytes.
- The loader checks the magic number, the version, and the checksum.
- The loader checks the date, the match between the stored date and the file name, each slot flag (0 or 1), each ingredient count (0 to 5), and the exact file size.
- The app removes terminal control characters (ESC, C0 and C1 controls, DEL) from meal names and ingredients when it saves and when it loads. A file cannot change your terminal with escape sequences.
- The XOR-8 checksum (a one-byte check value made with the exclusive OR operation) finds accidental damage only. It does not protect against a person who can write to the data directory.

Report a security problem with a private GitHub security advisory. Do not open a public issue:

`https://github.com/lstbob/bobismft/security/advisories/new`

## File format

A meal plan file is a binary file with the extension `.ohb`. All integers are little-endian.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | magic `0x4F484F42` |
| 4 | 1 | version `2` |
| 5 | 1 | checksum: XOR of bytes 6 to the end |
| 6 | 12 | year, month, day (3 × int32) |
| 18 | … | 4 slots in the order Breakfast, Lunch, Dinner, Snack |

Each slot starts with a 1-byte flag. The flag is 0 when the slot has no meal. The flag is 1 when the slot has a meal. If the flag is 1, a 308-byte meal record follows:

- name: 64 bytes, NUL-padded.
- 5 ingredients: 48 bytes each, NUL-padded.
- ingredient count: int32.

NUL-padded means that the unused bytes are zero bytes (NUL).

The app uses the file name `YYYY-MM-DD.ohb` for each day.

## Development

### Tests

Run the unit tests for every module:

```sh
make test
```

Run the same tests with AddressSanitizer (ASan) and UndefinedBehaviorSanitizer (UBSan):

```sh
make test-asan
```

Caution: The storage tests set `BOBISMFT_DATA_DIR=data`. They use the `data` directory inside the repository and delete their files. Do not keep your meal plans in that directory.

### Build hardening

The Makefile uses these flags:

- Warnings: `-Wall -Wextra -Wpedantic -Werror -Wformat=2 -Wshadow -Wvla`
- Fortify source, level 2: `_FORTIFY_SOURCE=2`
- Stack protector: `-fstack-protector-strong`
- Position-independent executable (PIE)
- Full RELRO (relocation data is read-only after the program loads): `-z relro -z now`

### Project structure

```
├── main.c              Command-line entry point
├── core/               Dates, meal plans, storage, input, editor
│   ├── include/
│   ├── src/
│   └── tests/
└── renderer/           Terminal UI (raw mode, keys, grids)
    ├── include/
    ├── src/
    └── tests/
```

## Sources

- XDG Base Directory Specification: https://specifications.freedesktop.org/basedir-spec/latest/ (data directory order).
- GitHub documentation, "Privately reporting a security vulnerability": https://docs.github.com/en/code-security/security-advisories/guidance-on-reporting-and-writing-information-about-vulnerabilities/privately-reporting-a-security-vulnerability
- All other content comes from the source code of this repository (version 0.2.0).
