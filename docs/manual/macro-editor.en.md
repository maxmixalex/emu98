# Creating and editing scripts

## Files and editor

Keyboard macros and automated tests share the program editor and the `.e98bas` extension. Select an existing macro in the keyboard macro manager to preview it and open its source in the program editor to edit it. Built-in macros are read-only. Save a copy to make changes.

Press Ctrl+Space to complete a name and Ctrl+Shift+Space for parameters. Place the cursor on the name following `CALL` and press F12 to reach its definition. Ctrl+F opens Find and Ctrl+H expands Replace.

## How execution mode is selected

A `RUN`, `DOWN`, `UP` or `ASSERT` statement anywhere in a file makes the entire file a test, even inside a procedure that has yet to be called or a branch that is skipped. Words in comments and key names such as the one in `TAP DOWN` do not affect the choice.

Each test must execute at least one assertion. Use `TAP`, `HOLD` and `WAIT` for playback on the current calculator.
