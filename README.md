# Fclip

A command-line file clipboard for Linux and macOS.
Copy, cut, and paste files and directories in the terminal.

## Requirements

- Platform: Linux or macOS

### Using `install.sh`

- `bash` and `~/.bashrc`
- Compiler:
  - Linux: `g++ 9+` or `clang++ 9+`
  - macOS: Apple Clang 11+ (Xcode 12+)

### Without `install.sh`

- Any C++17 compiler and standard library

## Usage

```
  fclip copy <path...>   snapshot paths into clipboard (copy mode)
  fclip cut  <path...>   put paths into clipboard (cut mode)
  fclip paste [num]      paste all, or only the num-th item, into current directory
  fclip list             show clipboard contents
  fclip clear            clear clipboard
  fclip -h, --help       show this help
```

<!-- [中/Eng](暂时先空着，用来放将来添加的中文页面链接) -->
