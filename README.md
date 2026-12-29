# yasvi

Yet Another Simple VI: a small vi-like text editor for
[YasOS](https://github.com/matgla/yasos.zig), written in C on top of ncurses.

## Features

- vi modes, motions and ex commands, auto-indent, search highlighting
- word, file and module name completion (the menu opens while you type)
- ctags navigation (`Ctrl-]`, `:tag`, `Ctrl-T`), file tree, `:man`, `:make`,
  `:term`, crash-recovery autosave
- syntax highlighting for C, yasc, Zig, PIO and Makefiles

`:help` inside the editor lists the keys and commands.

## Building

In the YasOS tree the editor is built by `build_rootfs.sh` with the TinyCC
cross compiler (`armv8m-yasc`) and installed as `vi`.

On a PC, inside the YasOS tree, once `libs/yasos_curses` is built:

```sh
make CC=gcc
./build/vi file.c
```

## Tests

```sh
cd tests && make run
```

## License

GPL-3.0, see [LICENSE](LICENSE).
