# Runic - L-systems, turtle graphics and bitmap text on PPM images

`runic` is an interactive command-line program written in C that draws on images. It reads commands from `stdin`, one per line, and can:

- load and save color images in the binary **PPM (P6)** format;
- load an **L-system** (Lindenmayer system) from a file and generate its derivations;
- draw the L-system on the image with **turtle graphics**, using **Bresenham's line algorithm**;
- load a bitmap font in **BDF** format and write text on the image;
- scan the raw bits of the image for patterns that a noisy reader could misread (`BITCHECK`);
- **undo** and **redo** any command that changes the state.

![Fractal bush drawn with runic](examples/bush.png)

*A fractal bush drawn from `examples/bush.lsys` (4 derivations, 22.5° angle), with text written using a BDF font.*

## Build

Requirements: `gcc` and `make` (Linux or WSL).

```bash
make          # builds the runic executable
make clean    # removes it
```

The code compiles with `-Wall -Wextra -std=c99` without warnings and links the math library (`-lm`).

## Usage

```bash
./runic
```

Then type commands, one per line, until `EXIT`. Input can also be redirected from a file: `./runic < commands.txt`.

### Commands

| Command | What it does | Undoable |
|---|---|---|
| `LOAD <file>` | Loads a PPM (P6) image and replaces the current one | yes |
| `SAVE <file>` | Saves the current image as PPM | no |
| `LSYSTEM <file>` | Loads an L-system from a `.lsys` file | yes |
| `DERIVE <n>` | Prints the n-th derivation of the current L-system | no |
| `TURTLE <x> <y> <step> <angle> <turn> <n> <R> <G> <B>` | Draws the n-th derivation of the L-system on the image | yes |
| `FONT <file>` | Loads a BDF bitmap font | yes |
| `TYPE "<text>" <x> <y> <R> <G> <B>` | Writes text on the image with the current font | yes |
| `BITCHECK` | Prints the pixels that could be misread (see below) | no |
| `UNDO` | Reverts the last undoable command | - |
| `REDO` | Re-applies the last undone command | - |
| `EXIT` | Frees all memory and exits | - |

Anything else prints `Invalid command`. Coordinates start from the **bottom-left** corner of the image and angles are in degrees.

### Example session

```
$ ./runic
LSYSTEM examples/koch.lsys
Loaded examples/koch.lsys (L-system with 1 rules)
DERIVE 2
F+F--F+F+F+F--F+F--F+F--F+F+F+F--F+F
UNDO
DERIVE 1
No L-system loaded
REDO
Loaded examples/koch.lsys (L-system with 1 rules)
EXIT
```

### Drawing your first image

The program draws on an existing image, so you need a blank one first. This creates a white 500x500 PPM image:

```bash
{ printf 'P6\n500 500\n255\n'; head -c 750000 /dev/zero | tr '\0' '\377'; } > blank.ppm
```

Then:

```
LOAD blank.ppm
LSYSTEM examples/bush.lsys
TURTLE 280 10 7.8 90 22.5 4 34 120 50
SAVE bush.ppm
EXIT
```

This starts the turtle at (280, 10), facing up (90°), with a step of 7.8 pixels and a 22.5° turn, and draws the 4th derivation in green. To also write text, load any BDF font with `FONT` and use `TYPE`.

## File formats

### `.lsys` - L-system

```
F                 <- axiom
1                 <- number of rules
F F+F--F+F        <- rule: symbol, then what it is replaced with
```

At every derivation, each symbol that has a rule is replaced with its successor. Symbols without a rule stay the same. Two examples are in the [`examples/`](examples) folder: a Koch curve and a fractal bush.

### Turtle symbols

| Symbol | Action |
|---|---|
| `F` | moves forward by `step` and draws a line |
| `+` | turns left by `turn` degrees |
| `-` | turns right by `turn` degrees |
| `[` | saves the current position and angle |
| `]` | goes back to the last saved position and angle (without drawing) |
| other | ignored |

## Code organization

Everything is in `runic.c`, in this order:

1. **Structs**, grouped by feature: image (`pixel`, `ppmimage`), L-system (`rule`, `lsystem`), font (`glyph`, `font`), the program state (`state`), the undo/redo stacks (`point`, `test`) and the turtle (`turtle_state`, `turtle_stack`). `pi` is defined at the top for `sin` and `cos`.
2. **Conversion helpers**: degrees to radians, int to string, hexadecimal to bytes.
3. **Drawing**: `draw_pixel` and `draw_ln`.
4. **Stacks**: push and pop for the undo/redo stacks and for the turtle stack.
5. **Memory**: allocation, then the functions that free an L-system, a font, a whole stack and everything on exit.
6. **Copying**: deep copies of an image, an L-system, a font and a whole state. They are used by undo/redo and keep the same copying code from being written twice.
7. **Commands**, one function per command (`execute_load`, `execute_lsystem`, `execute_turtle`, ...). Some have a `helper_` function that parses the arguments, so `main` and the command functions stay short.
8. **`main`**: allocates the state, then reads commands with `fgets` in a loop, strips the newline and calls the right function with an `if` / `else if` chain.

Comments are placed either before a block of code or on the same line. Abbreviated variable names have a comment explaining them.

## How it works

### Program state and undo/redo

All the data lives in one `state` struct: the current image, L-system, font, and the last message printed (used by `REDO`). The program keeps the current state plus two stacks of states, `undo_stack` and `redo_stack`, implemented as linked lists.

- Before an undoable command changes anything, `save_undo` makes a **deep copy** of the whole state (image pixels, L-system rules, every glyph of the font) and pushes it onto the undo stack. The redo stack is emptied, since a new command makes the old "future" invalid.
- `UNDO` pushes the current state onto the redo stack and pops the previous one from the undo stack.
- `REDO` does the opposite and prints the saved message again (for example `Loaded ...`).

Because each state is a full copy, undoing never has to know how to reverse a specific command.

### Images

`read_image` reads the text header (`P6`, width, height, max value), then reads all the pixels in one `fread` into an array of `pixel` structs (`r`, `g`, `b`). `write_image` does the reverse with `fprintf` and `fwrite`.

In the file, rows go from top to bottom, but the program's coordinates start at the bottom-left. `draw_pixel` flips the y coordinate and ignores pixels that fall outside the image.

### L-systems

`execute_lsystem` reads the axiom and the rules into dynamically allocated strings. `one_derivation` makes a single derivation in two passes: first it computes the exact length of the result, then it allocates it and fills it in, replacing each symbol with its successor (`find_successor`). `derive` applies this `n` times, starting from a copy of the axiom.

### Turtle graphics

`execute_turtle` derives the string, then walks through it with a turtle state (`x`, `y`, `angle`, stored as `double`s):

- for `F`, it computes the new position with `cos` / `sin`, rounds both ends to integers and draws the segment with `draw_ln`, an implementation of **Bresenham's line algorithm**;
- `+` and `-` change the angle;
- `[` and `]` push and pop the turtle state on a separate stack (`turtle_stack`), which is how branches are drawn.

### Fonts and text

`execute_font` reads the BDF file line by line, character by character with `realloc`, so lines of any length work (some fonts have very long names). It keeps only what it needs: the font name (`FONT`) and, for every character, `ENCODING`, `DWIDTH`, `BBX` and the `BITMAP` rows. The hexadecimal rows are converted into bytes (`hex_to_byte`). The glyphs are stored in an array of 256 pointers, indexed by character code, so finding a glyph is instant.

`execute_type` goes through the text, and for every character it checks each bit of the glyph's bitmap. Every bit set to 1 becomes a pixel, placed using the glyph's offsets (`bbxoff`, `bbyoff`). After each character, the cursor moves by `dwx`, `dwy`.

### Bit check

`BITCHECK` treats all the pixel bytes of the image as one long string of bits (row by row, R, G, B for every pixel). It slides a 4-bit window over it, one bit at a time, and looks for the patterns `0010` and `1101`: in both, the third bit is different from the two equal bits before it and the bit after it, so a noisy reader could read it as the same value as its neighbours.

For every match, it finds which pixel and which color channel contain that third bit, flips it with XOR and prints what the pixel would look like if it were misread. For example, in a 2x1 image whose first pixel is `(18, 0, 0)` and second is white, the red value `18` (`00010010`) contains `0010` twice:

```
LOAD tiny.ppm
Loaded tiny.ppm (PPM image 2x1)
BITCHECK
Warning: pixel at (0, 0) may be read as (2, 0, 0)
Warning: pixel at (0, 0) may be read as (16, 0, 0)
```

### Memory

Everything is allocated dynamically and freed on `EXIT`, including every state saved on the undo and redo stacks.
