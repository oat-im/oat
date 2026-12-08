# Terminal UI

Build full-screen terminal programs with `oat::tui`: a model, an update function and a view, drawn with widgets, charts and images.

The guide builds one program, `tea-stand`, for a bubble tea stand at a weekend market. Each chapter starts from something the stand needs and adds it to the program in steps, with a screenshot of the result. It starts from the loop and the reason a program is divided into a model, an update and a view, then covers drawing, layout, widgets, input, charts and images, and ends with running the same program over something that is not your own terminal.

## Chapters

<!-- chapters -->
1. [Your first terminal app](01-first-app.md): Take over the terminal, run a loop of messages and draw a counter that reacts to keys, in the structure every `oat::tui` program uses.
2. [Model, update and view](02-model-update-view.md): Keep the program's state in one struct, change it only in `update`, and draw every frame from it in `view`.
3. [Cells, colours and text](03-drawing.md): Draw into the frame yourself: put text at a cell, fill rectangles, and style both with colours and attributes.
4. [Layout](04-layout.md): Divide the window into rectangles with constraints, share one layout function between drawing and mouse clicks, and survive a resize.
5. [Widgets](05-widgets.md): Draw boxes, lists, tables, tabs, gauges, logs and sparklines from plain structs, and keep selection and scrolling in your model.
6. [Keys, mouse and messages](06-input.md): Tell every kind of message apart, react to keys, clicks and pastes, and let `update` ask the loop for side effects with commands.
7. [Charts](07-charts.md): Turn arrays of numbers into bar charts, line charts, histograms, heatmaps and more, and pick the right chart for the data you have.
8. [Images and what the terminal can draw](08-images.md): Show pixel images in the terminal, move and swap them, and write a program that still works where the terminal has no graphics at all.
9. [Other terminals: tests, sockets and sinks](09-beyond-the-console.md): Run the same model, update and view without `Application`: in a test that needs no terminal, or for a user at the far end of a connection.
<!-- /chapters -->
