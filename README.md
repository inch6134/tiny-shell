# Tiny Shell (tsh)

## Overview

This project implements a **simple Unix shell** in C. The shell can run both foreground and background jobs, supports basic job control (stop, continue, terminate), and handles common signals correctly (e.g., `SIGINT`, `SIGTSTP`).

> **Note (Project Status):** This is a minimal learning project implementation meant to demonstrate job control and signal handling. It is *not* intended to be a full-featured production shell.

## Features

* Run external programs in the foreground or background
* Built-in commands:

  * `quit` – exit the shell
  * `jobs` – list background jobs
  * `fg` – bring a job to the foreground
  * `bg` – resume a job in the background
* Signal handling:

  * `Ctrl-C` (`SIGINT`) – terminate the foreground job
  * `Ctrl-Z` (`SIGTSTP`) – stop the foreground job

## Build Instructions

Compile the shell with:

```bash
make
```

This produces the `tsh` executable.

## Usage

Start the shell:

```bash
./tsh
```

Run programs:

```bash
tsh> /bin/ps # run in the foreground
tsh> /bin/ps &   # run in the background
```

Job control:

```bash
tsh> jobs           # list active jobs
tsh> fg %1          # bring job 1 to foreground
tsh> bg %2          # resume job 2 in background
```

Exit:

```bash
tsh> quit
```

## Future Improvements

Possible extensions that would make the shell more capable:

* Support for **pipes** (`|`) and **I/O redirection** (`<`, `>`)
* Command history and line editing
* Tab completion for commands and filenames

## Cleaning Up

Remove build artifacts with:

```bash
make clean
```

---
