# "Open with Calloo" in Skerry

What Calloo offers, so that Skerry can show an entry in its menu. The entry itself belongs to Skerry.

## Calling Calloo

```text
Calloo.exe [--] <file> [<file> ...]
```

- Everything is a file. There are no options, and `--` in front is allowed.
- Paths with spaces, umlauts and more than 260 characters work. Relative paths count from the current folder.
- If Calloo is running already, the files open there as tabs, and the second start ends at once.
- Files that cannot be opened are named in a notice in Calloo. The exit code says nothing about them.

## Which files

`.mid` and `.midi`, in any case. Several selected files are passed in one call.

## Finding Calloo

Calloo writes its path for the current user, only if the user turns that on under "About Calloo" in the settings:

```text
HKCU\Software\Microsoft\Windows\CurrentVersion\App Paths\Calloo.exe
    (Default) = full path of the program that the user starts
```

- No administrator rights are needed.
- Turning it off removes the key again. Nothing else is written.
- Without the key, Skerry looks for `%LOCALAPPDATA%\Programs\Calloo\Calloo.exe`, where the single program
  unpacks itself. The entry is only shown if one of these files exists.
- `ProgramRegistration` in Slipway does this, for all programs of the family.
