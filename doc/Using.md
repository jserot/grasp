# Basic concepts

**Grasp** manipulates _models_. A _model_ is a collection of _diagrams_ with a set of global
_inputs_, _outputs_ and (shared) _variables_. I/Os and variables are typed. _Stimuli_ can be
attached to global inputs to perform simulations of the model. 


## Creating a model

After launching the application, invoke the `New model` action from the `File` menu. This creates a
new model, with a single diagram, and add two panels in the main window : one for editing this diagram
and another for editing the globals I/Os and variables of the model.

![](./snaps/newmodel.png)

## Adding I/Os

Click the `Add` button in the `Model` panel (this panel is _dockable_ window; it can be detached
from the main window if necessary and/or closed by (un)selecting the `Model` item in the `View`
menu).

When adding an input, output or global (shared) variable, give its name and type. A name already used by
another input, output or variable is shown with a red frame and an explanation under the panel; if it is not
corrected, the previous name is restored when leaving the field.

For inputs, it's possible to also attach stimuli (this is only required for simulating the model) : see
[Attaching stimuli to inputs](#attaching-stimuli-to-inputs) below. Changing the type of an input deletes its
stimuli (after confirmation), since they are only meaningful for the previous type.

There are four kinds of integers, the size being given in the field following the type :
- `int` (empty size field) : signed integers, without size (mostly for simulation)
- `int` with a range `min:max` (ex: `0:9` or `-8:7`) : values from `min` to `max` (type `int<0:9>`). The range is
  checked when a value is assigned (by the simulator and in VHDL)
- `uint` with a number of bits `n` (ex: `8`, required) : unsigned values from 0 to 2^n-1 (type `uint<8>`), computed
  modulo 2^n (255+1 gives 0)
- `sint` with a number of bits `n` (ex: `8`, required) : signed values from -2^(n-1) to 2^(n-1)-1 (type `sint<8>`),
  in two's complement (127+1 gives -128)

The bit level operations (shifts, `&`, `|`, `^`, bit extraction `x[i]` and `x[hi:lo]`) are only allowed on `uint`
and `sint` values. Integers of different types cannot be mixed in an expression : one of them must be converted
with the `::` operator (ex: `a:=n1::uint<16>`, if `a` has type `uint<16>` and `n1` type `uint<8>`). A value of
another integer type is however implicitly converted when assigned to an `int` variable or output (without range),
or compared to an `int` value. Typing errors are reported while the guard or action is typed. Some of them can only
be detected when the whole model is compiled (by `Check model`, or when generating code or simulating). See the
`rfsm` user manual (section "Integers") for the details, and the (few) differences between the simulation and the
generated code. Models created with previous versions of Grasp, where the type `uint<8>` was written `int<8>`, are
converted when they are opened.

![](./snaps/add_io.png)

## Adding a state to a diagram 

Select the ![](./imgs/state.png) button in the toolbar and click on the
  diagram editing panel. A pop-up dialog gives the opportunity to set the name of the added state and,
  possibly, to attach output valuations. Click `Done` when finished. An invalid or already used name is
  shown with a red frame (and `Done` is disabled) until it is corrected; invalid valuations are shown in
  the same way, with an explanation under the list, when clicking `Done`.

## Adding a transition to a diagram 

Select the ![](./imgs/transition.png) button, click on
  the start state and, keeping the mouse button pressed, go the end state and release mouse button.
  A popup dialog gives the opportunity to document the transition, by specifiying the triggering
  event and the associated guards and actions. Note that adding a transition requires that at least
  one input with type `event` has been attached to the model. As for states, click `Done` when
  finished : invalid guards or actions are then shown with a red frame, with an explanation under the
  list, and the dialog is left opened until they are corrected. Each guard and each action must be
  given on its own row (commas are not allowed).

To add a **self transition** (from a state to itself) , select the ![](./imgs/loop.png) button
  and click on start state (the location of the click will decide on that of the transition).

To add an **initial transition**, select the ![](./imgs/initstate.png) button, click near the
  initial state and, keeping the mouse button pressed, go the  initial state and release mouse
  button. A pop-up dialog gives the opportunity to add actions to the initial transition.
  Click `Done` when finished.

To **move a state**, select the ![](./imgs/select.png) button and drag the state.

## Editing a state or a transition

Select the ![](./imgs/select.png) button, and right-click (or Ctl-Click on a Mac) on the corresponding item.
Alternatively, select the item (click on it) and press `Return`.

The `High priority` box of the transition editor gives the transition a high priority : when several
transitions leaving the same state can be taken at the same time, the high priority ones are taken first.
The label of a high priority transition is prefixed by `!` in the diagram.

## Deleting a state or a transition

select the ![](./imgs/delete.png) button
and click on the state or transition (deleting a state will also delete all incoming and
outcoming transitions).

Alternatively, select the item(s) to delete (click on them, holding the `Cmd` (`Ctrl`) key to select
several items) and press `Delete` (or `Backspace`).

## Keyboard shortcuts, zooming and moving around a diagram

Once a diagram has been clicked :
- `Delete` (or `Backspace`) deletes the selected items
- `Escape` clears the selection and goes back to the selection mode (![](./imgs/select.png) button)
- `Return` edits the selected item (state or transition)

The diagram can be zoomed in and out with the mouse wheel (or a two-finger scroll on a trackpad) while
holding the `Cmd` (`Ctrl`) key, or with a pinch gesture on a trackpad; the zoom is centered on the pointed
location. The zoom can also be set from the menu opened by right-clicking on the background of the diagram.

The diagram can be moved around by scrolling, or, in selection mode, by dragging its background.

## Changing the name of the diagram or add local variables

The name and local variables of the current diagram are shown in the `Diagram` panel, next to
the `Model` panel (click on its tab to show it). The panels can be shown or hidden from the `View` menu.

Right-clicking on the background of a diagram also shows this panel, and opens a menu for changing
the zoom of the diagram, adding a new diagram, duplicating, deleting or checking the diagram.

## Adding / removing a diagram from a model

For adding a new diagram, invoke the `Add diagram to model` action from the `Model` menu (or the `New
diagram` entry of the menu opened by right-clicking on the background of a diagram). The new diagram is
given a default name, which can be changed in the `Diagram` panel.

Adding a diagram can also be performed by invoking the `Duplicate current diagram` action from the
`Model` menu (or the `Duplicate diagram` entry of the right-click menu). In this case, the added diagram
is a copy of the current one. The `Diagram` panel is then shown, with its name selected, so that it can be
renamed accordingly.

For removing a diagram, click on the close button of its tab (or select the `Delete diagram` entry of the
right-click menu) and confirm.

## Saving and loading

* Models can be saved to (resp. read from) files by invoking the `Save` or `Save as` (resp. `Open`)
  actions from the `File` menu. 
* The `Open recent` sub-menu of the `File` menu lists the last opened or saved models.

## Undoing and redoing

All the modifications of a model (diagrams, states, transitions, I/Os, stimuli, ...) can be undone and
redone with the `Undo` and `Redo` actions of the `Edit` menu (`Cmd+Z` and `Cmd+Shift+Z` on macOS, `Ctrl+Z`
and `Ctrl+Shift+Z` or `Ctrl+Y` elsewhere). The history is reset when a model is created or opened.
  
## Compiling

The `Compile` menu is used to generate various representations of the model and to simulate it. 

Compilation options can be adjusted, for each target representation, by invoking the `Compiler
options` action from the `Configuration` menu.

### Exporting diagrams and models as images

The `Export current diagram as image` action of the `Model` menu (or the `Export diagram as image` entry
of the menu opened by right-clicking on the background of a diagram) saves the current diagram, as it is
drawn in Grasp, in a PNG or PDF file (the format is given by the extension of the file name). No external
tool is needed.

The `Export model as images` action of the `Model` menu exports all the diagrams of the model. A dialog
first asks for the format (PNG or PDF) and for the kind of export :
- `One file per diagram` : a name is then asked, and each diagram is saved in a file named
  `<name>_<diagram>.png` (or `.pdf`). The existing files which would be replaced are listed first
- `A single file with all the diagrams, side by side` : the diagrams are drawn in a single image (or PDF
  page), each one in a frame with its name. Two options can be selected in this case :
  - `Show the local variables of each diagram` : the local variables (name and type) of a diagram are
    listed in its frame, between its name and its drawing
  - `Show the global variables of the model` : the global variables are listed in a separate frame,
    placed before the diagrams

Empty diagrams are not exported.

### DOT

It is also possible to display diagrams and models using the [dot](https://graphviz.org) format and
program. This generally produces nicer representations. For this the
[Graphviz](http://www.graphviz.org) package must be installed separately (they are _not_ included in
the `Grasp` distribution) and the path to the  provided executables must be specified using the
`Compiler and tools` panel accessible from the `Configuration` menu.

The `Generate DOT representation` action (from the `Compile` menu) generates (and displays) a `.gif` image
describing the entire model.

The`Generate DOT representations` generates a single `.gif` file for each diagram of the model. 

When the `dot` program cannot be found, a message proposes to export the current diagram as an image
instead (see above).

### CTask, SystemC and VHDL

Invoke the corresponding action in the `Compile` menu. The generated code is produced in a separate
window. When multiple files are produced, these files are displayed in separate tabs. 

For `SystemC` and `VHDL`, the generated code may include or not a testbench for simulation.


### RFSM

The `Generate RFSM code` generates the representation of the model for the
[rfsmc](https://github.com/jserot/rfsm) compiler. This representation is that used internally to
compile the model to other formats. It normally won't be used by the casual user.
  
## Attaching stimuli to inputs

In the `Model` panel, each input has a button labelled `Stim` if stimuli are attached to it, `-` otherwise
(the number of stimuli is given in its tooltip). Clicking on this button opens the stimuli editor, which
shows the stimuli of all the inputs as chronograms (one track per input), the track of the clicked input
being highlighted.

![](./snaps/stim_ed.png)

In this editor :
- a left click in a track adds a stimulus at the corresponding date (an event for an input with type
  `event`, a value change otherwise). A dialog lets the date (and, for a value change, the value) be
  adjusted. The clicked date is rounded to the nearest multiple of the `Time precision` value (0 for no
  rounding)
- a left click on an existing stimulus edits it, a right click deletes it (after confirmation)
- a right click in an empty part of an event track fills it with periodic events (start date, period and
  end date are asked in a dialog)
- the `Clear` button of a track deletes all its stimuli (after confirmation)
- `Tmax` sets the displayed time range, and the `Zoom +`, `Zoom -` and `Zoom Fit` buttons its scale

Click `Close` to apply the changes (or `Cancel` to discard them). The dates of the stimuli are then rounded
to integers and the values of boolean inputs set to 0 or 1, the adjustments, if any, being reported.

## Simulating

Provided that stimuli have been attached to inputs (see above), the model can be simulated by invoking the
`Run simulator` action of the `Compile` menu.

The simulation results (the generated `.vcd` file) are displayed in a separate window, as chronograms
(one track per signal : arrows for events, levels for booleans, labelled bands for integer values and
states).

![](./snaps/vcd_viewer.png)

In this window :
- the `Zoom in`, `Zoom out` and `Fit` buttons change the time scale, as `Cmd+wheel` (`Ctrl+wheel`) or the
  pinch gesture on the chronograms. The wheel alone scrolls the view
- a click on the chronograms places a cursor, and the values of the signals at this date are shown next
  to their names. The cursor snaps to the nearest change; the `Left` and `Right` keys move it to the
  previous / next change, and `Escape` hides it
- the signals can be reordered by dragging their names (or with the menu opened by right-clicking on a
  name, or with `Alt+Up` / `Alt+Down` after selecting one). The `Save layout` button saves this order
  in a `.gtkw` file, named after the `.vcd` file, which is read when the results are displayed again
  (only the list of signals of an existing `.gtkw` file is replaced)

### Using gtkwave

The simulation results can also be displayed with [gtkwave](http://gtkwave.sourceforge.net) (or another
external VCD viewer), which offers more advanced features (signal formats, markers, searches, ...). This
application is not included in the Grasp distribution : it must have been installed beforehand. For
using it
- select the `-vcd_external_viewer` option in the `Sim` tab of the `Compiler options` window (`Configuration`
  menu)
- check the path to the viewer (`VCDVIEWER` entry, `gtkwave` by default) in the `Compiler paths` window
  accessible from the `Compiler and tools` action of the `Configuration` menu

The `Run simulator` action then launches `gtkwave` on the generated `.vcd` file, with the `.gtkw` file of
the same name if it exists (for instance the one written by the `Save layout` button of the built-in
viewer, or by `gtkwave` itself). If the viewer cannot be found, a message is displayed and the results are
shown by the built-in viewer.

### Animating a simulation

The `Generate animation` action of the `Compile` menu simulates the model and writes an animation of the
results in an HTML page, named after the model and placed next to the `.vcd` file. This page is opened in
the default web browser. It is self-contained (it can be copied or sent as is) and can be read by any
recent browser.

The page shows all the diagrams of the model side by side, with the active state of each diagram
highlighted (in a darker color when it has just been entered), and a table giving the values of the
signals (in the order of the `.gtkw` file, if any). Events occurring at the current date and values that
have just changed are highlighted.

![](./snaps/animation.png)

The animation proceeds by steps, one for each date of the simulation results :
- the buttons on top go to the first, previous, next or last step, and the slider to any step. The `Left`
  and `Right` keys go to the previous / next step, `Home` and `End` to the first / last one
- the `Play` button (or the `Space` key) plays the animation, at the speed selected in the `Speed` menu,
  and pauses it
- the `Zoom` menu changes the size of the diagrams

# Trouble-shooting, debugging

When running, the application writes a log file, named `grasp.log`, which can be inspected to
diagnose problems. This file is located
- in `~/.local/share/grasp/` under Linux
- in `~/Library/Application Support/grasp/` under MacOS
- in `C:\Users\<User>\AppData\Roaming\grasp\` under Windows.

This file is overwritten each time the application is launched: copy it before launching the
application again if its content is needed.

A possible cause is an invalid (or already used) port number for the socket used to communicate
with the underlying `rfsmc` compiler server (default value: 51000). In this case, change the
`SOCKETPORT` entry of the application configuration file `grasp.conf`, located
- in `~/.config/grasp/` under Linux
- in `~/Library/Preferences/grasp/` under MacOS
- in `C:\Users\<User>\AppData\Roaming\grasp\` under Windows.

Since all the instances of the application use the same port, only one of them can run at a time.
