# Release archives

After any code change, rebuild both release archives before completing the task. Use `make -f makefile_archive SYS=AOS4` for `rVNCd.lha` and `make -f makefile_archive SYS=AOS3` for `rVNCd_aos3.lha`. Set `AMISSL_CFLAGS` to the AmiSSL SDK include directory when the AmigaOS 4 compiler needs it. The archive targets test each package before replacing the previous version.

In every server archive, name the executable `rVNCd` and its Workbench
icon `rVNCd.info`, regardless of build options.

Strip every built executable. Use the AmigaOS 4 strip tool for ELF and
pass `-s` to the AmigaOS 3 Hunk linker.

## C style

Apply these rules to new and edited C code. Match nearby alignment and keep
formatting changes within the scope of the task.

### File headers

Start each new `.c` file with one blank line, then the SPDX and copyright
notice, a `// --` separator, the include directives, and another `// --`
separator. Leave one blank line between these groups and after the second
separator. Use the actual copyright holder and years. Preserve existing
license and attribution notices when copying or adapting code.

```c

/*
** SPDX-License-Identifier: GPL-3.0-or-later
** Copyright (c) YEAR NAME
*/

// --

#include "rVNCd.h"

// --

```

### Layout

- Indent C source and headers with tabs. Keep the surrounding alignment.
- Put the return type and any qualifiers, such as `static`, on a line above
  the function name and parameter list. Separate function definitions with
  `// --` on its own line, with a blank line on each side.
- Put block braces on their own lines, aligned with the statement that
  opens the block. Place `else` and `else if` on the next line after the
  previous block's closing brace.
- Use a space before the opening parenthesis in a function declaration,
  function call, or control statement. Use spaces inside nonempty parentheses,
  as in `CheckTile ( cfg, tile )` and `while ( running )`. Leave empty
  parentheses together, as in `GetValue ()`.
- For a null or false check, prefer `if ( ! ptr )`. Parenthesize each
  operand of `&&` and `||`. When mixing those operators, group them
  explicitly, as in `while ( ( ( ready ) && ( running ) ) || ( pending ) )`.
- Separate standalone calls, statements containing calls, and completed
  control-flow blocks from surrounding statements with one blank line.
  This includes assignments from calls and conditions that call functions.
  Leave one blank line before an `if` that follows another statement.
  Omit padding immediately inside braces. Keep consecutive assignments
  without calls together.

### Declarations and returns

- Declare one local variable per line at the start of its function or block.
  List `struct` and `enum` locals first, including pointers to those types.
  If both groups are present, leave one blank line before the other locals.
- Declare locals without initializers when they can be assigned separately.
  Put initial assignments after the declarations and separate them from both
  the declarations and the following logic with a blank line. Keep
  initializers where later assignment would be invalid, such as for
  `const` locals.
- Use the project's types where appropriate, including `U8`, `U16`,
  `U32`, `S32`, and `PTR`, and its `TRUE` and `FALSE` constants.
- Write value returns as `return ( value );` and bare returns as `return;`.
  Leave one blank line before a return that follows another statement or
  block.

```c
static S32
CheckTile ( struct Config * cfg, U32 tile )
{
	struct TileInfo * info;

	S32 result;

	if ( ! cfg )
	{
		return ( FALSE );
	}

	info = FindTile ( cfg, tile );

	if ( ( info ) && ( info->W > 0 ) )
	{
		result = TRUE;
	}
	else
	{
		result = FALSE;
	}

	return ( result );
}
```
