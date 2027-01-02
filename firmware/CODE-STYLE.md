# C code style

The firmware should be easy to read for someone who just started with C. The structure follows [esp32-components](https://github.com/MJLHThomassen/esp32-components).

## Folders and files

Every part of the stick is a component: a folder in `components/`.

```text
components/storage/
  CMakeLists.txt          the files of this component, and the components it uses
  include/
    storage.h             what other components can use
    storage_list.h
  storage.c
  storage_fat.h           only used inside this component
  storage_fat.c
  storage_list.c
```

- Every file does one thing. If you need "and" to say what a file does, split it.
- Try to keep a file under 300 lines and a function under 40 lines.
- Don't write a function that only calls one other function. Call that function directly. It is fine if the new function makes a difficult call easy, like `format_ip(ip)` around `snprintf()`, or if a library asks for the function.
- File names start with the name of the component.

## Names

| What | Example | Rule |
| --- | --- | --- |
| Function in a header | `storage_list_files()` | Starts with the name of the header or the component. Then says what it does. |
| Function for one file | `static bool make_room()` | `static`, and no prefix. So a function without a prefix is always in the same file. |
| Function that answers yes or no | `storage_is_ok()` | Has `is`, `has` or a similar word |
| Variable for one file | `static bool s_is_ok` | Starts with `s_` |
| Type | `sync_file_t` | Ends with `_t`. The struct itself ends with `_s`, an enum with `_e`. |
| Constant | `MAX_WAIT_S` | Capital letters. In a header, it starts with the name of the component. |
| Number with a unit | `idle_ms`, `total_bytes` | Ends with the unit |

Write words in full: `length`, not `len`.

## Comments

- Start with one simple sentence that says what the function does. Leave the comment out if the name already says enough.
- Functions in a header always have a comment. Explain the parameters and the return value there.
- Explain words that a beginner doesn't know, like DNS or FAT.
- Inside a function, only explain why something is done.

## Code

- Handle problems first and return. Then the normal path is not indented.
- Put `{ }` around every `if`, `for` and `while`, each on its own line.
- Give a value a name if it isn't clear: `bool was_short_press = ...`.
- Don't put a `? :` inside another `? :`.

## Example

```c
/**
 * @brief Remove a file or an empty folder.
 *
 * @param[in] full_path The path, for example "/store/flower.pes"
 *
 * @return true if it doesn't exist anymore
 */
bool sync_remove_path(const char* full_path);
```

## Formatting

`tools/format.sh` formats all C files. It needs clang-format: `pip install clang-format==23.1.8`.
