# LogiCim Application

The LogiCim application puts LogicimLib's editor ([LogiCim Design](design.md)) in a WindowLib window laid out like
Logicim's, in IntelliJ IDEA's dark style.  It runs on Windows (GDI) and Linux (X11).

## Window

[`CLogicimApp`] makes the window, its content and the input, and runs them.  The content,
[`CLogicimWindowContent`], is the menu bar, the main toolbar (projects, the simulation's controls, rotate and
flip), a dock holding the circuit between a view stripe on the left and an add stripe on the right, and the status
bar.  It holds a [`CLogicimCircuit`], which is the editor ([`CCircuitEditor`]) and the project in it.

The dock's panes are the HCP65 IDE's ([Docking](../libraries/windowlib/docking.md)): the circuit is the one document,
which can't be closed, with Subcircuits on its left and Simulation, Faults and Tests below it, each movable,
floatable, auto hidden or hidden.  Window, Reset Window Layout puts them back.  The status bar shows the circuit edited, the
simulation and the path into it on the left; what undo has to say; and the pointer's grid position and the zoom on the
right.

[`CCircuitCanvas`] passes the pointer, buttons and keys to the editor in grid space, zooms with the wheel and pans
with button three; [`CCircuitCanvasDraw`] draws the background, grid and circuit through the geometry map.  The
canvas is drawn whole every paint ([`CCanvas::SetDrawnEveryPaint`]): its draw reads the circuit, and what it draws
is changed by edits, the simulation and the view without the canvas being told.  The rest of the window draws only
what changed ([Drawing and Speed](../libraries/windowlib/drawing.md)).  The windows are drawn with Vulkan and
presented through a swapchain ([Backends](../libraries/windowlib/backends.md)), or with GDI (X11 on Linux) if there's
no device that can, or with `#!text LogiCim -gdi`.

The dialogs (a component's properties, a new subcircuit, choosing a component, Go To, the file choosers, Settings) are
native windows shown modally ([Components](../libraries/windowlib/components.md)), not overlays inside the window:
WindowLib has many windows and a modal loop.  They are shown from the window's tick ([`CLogicimWindowTick`]), not from
the listener of the button or menu item that asked, because a modal dialog reads the input itself.  A properties
dialog is made from the view's [`CComponentProperties`]: a text field, check box or combo box a property, a titled
divider between groups.

## Commands and keys

Every menu item, tool button and key runs a command ([Input](../libraries/windowlib/input.md)).  Over the circuit
canvas the Circuit context's bare letters place components, as Logicim's keys do, and turn (r, R), flip (x, y) and
move (m) them, unless a text field has the focus.  Each library component and each subcircuit has a Place command;
a subcircuit's keys are the project's, saved with its circuit.  The subcircuit of an included file is placed from the
chooser and has no command.  Their keys are given in the component chooser ([`CLogicimComponentChooser`], laid out as
KiCad's symbol chooser), not in Settings' Keymap, which keeps the other commands' keys in the user's Keymap.xml.

A running simulation is stepped every 16 ms by the time since the last tick times the speed, 0.25 simulated
nanoseconds a millisecond by default, doubled or halved by the speed commands.  While it is powering up (a supply
ramping, a supervisor holding its power-on reset) it runs flat out instead, batches of events a tick, so a board's
millisecond ramps and 150 millisecond reset take seconds rather than hours ([`CLogicimCircuit::RunPowerUp`]).

Simulation, Power On/Off (Ctrl+Shift+P) is the board's power switch, not a click on a supply, as a click selects or
moves: it switches the selected supplies, or every supply when none is selected, and they ramp as they would
([`CCircuitEditor::SwitchPower`]).  Power Up at Zero, Random and at Half Supply choose what the project's chips
remember as their power comes, and Next Power-Up Seed gives another random power up; the choice is the project's,
saved with it, and takes effect as the simulation is next reset.  New projects and imports power up Random.

## Projects

LogiCim starts with an empty circuit, Main, simulated on its top path.  New Project; Load Project; Import KiCad
Schematic; and File, Recent Projects replace it; Save Project writes it as a circuits file (`#!text *.xml`, offered as
Logicim Projects).  Each project's start is kept in the editor's undo stack, so undo goes back past a load or an
import to the project before it, with its file.  A project with changes asks Save, Don't Save or Cancel before it's
closed, and before LogiCim exits.

A project can include other files, whose main circuits are its subcircuits
([Included files](design.md#included-files)).  The window's title has the project's file, and the included one's before
it while the circuit edited is in it: "Clock.xml in Computer.xml - LogiCim".  A tab on such a circuit has its file's
name too, as do Go To's circuits.  Save Project writes the included files that changed.  If something else has written
one since it was loaded, it asks first: Overwrite, Skip, which saves the rest and leaves the project with changes, or
Cancel ([`CLogicimWindowContent::AskToOverwriteFiles`]).  What loading a project's files had to say, one missing or a
pin gone, is in a dialog after it ([`CLogicimWindowContent::ShowLoadMessages`]).

What LogiCim keeps between runs is in the user's folder (`#!text %APPDATA%\LogiCim`, or `#!text ~/.config/LogiCim`
on Linux), written as soon as it changes ([`CLogicimSettings`]):

| File | Holds |
|---|---|
| Settings.xml | where Import KiCad Schematic and Load Project last opened |
| RecentProjects.xml | the projects loaded or saved last, latest first |
| Layout.xml | the window and its dock layout |
| Keymap.xml | the keys changed in Settings' Keymap |

## Navigation

A place ([`SCircuitPlace`]) is the circuit simulated, the path of instances into the circuit edited, and the zoom
and centre.  [`CLogicimWindowContent::ShowPlace`] is the one way the editor moves: it simulates the place's circuit
if it isn't the one simulated, enters each instance on the path ([`CCircuitEditor::EnterInstancePath`]) and sets
the viewport.  A place that's gone (its circuit removed, an instance on its path deleted) is refused and nothing
changes.

- **The Simulation tree** is the circuit simulated and its instances, nested, following the place edited; a double
  click enters an instance.  It makes all its nodes at once, with no lazy nodes: on the Audio Board import (27
  instances, 2204 components) the trees and Go To take no time to notice.
- **The Subcircuits tree** is what uses what: at the top the circuits nothing uses, under each the distinct
  circuits it uses.  Choosing one edits it, simulated on its own.
- **Tabs**: each is a place with its own canvas.  There is one editor, one simulation and one undo history: the
  active tab moves the editor there.  A visible tab that isn't active draws its own place, with the simulation's
  state if its place is in the circuit simulated.  Tabs that aren't edited follow the project: their paths are kept
  up to date, trimmed to what's left, and a tab whose circuit goes is closed (the first tab goes to the top
  instead).  The tabs are saved in the project's `#!text <Editor>` element.  Open in New Tab is on an instance's
  menu and both trees' menus.
- **Back and Forward** ([`CLogicimNavigationHistory`], 50 places) step through the moves between places: entering
  or leaving an instance, choosing a circuit, a tab, a tree's node, Go To.  Zooming and panning aren't steps.  They
  are on Control+Alt+Left and Right, as the IDE's are.
- **Go To** (Control+N) finds every component in the circuit simulated and in each of its instances, by name or by
  part ("U12 74HC00", with "Main > U1 > U3" after it), tunnels and labels by name, and circuits by name
  ([`CLogicimGoTo`]).  A component inside two instances is two results.  Choosing one enters its path, selects it
  and centres on it.

A place is LogicimLib's, so the editor keeps the tabs with the project.  The navigation commands are in the View
menu, as LogiCim has no Navigate menu.  Back and Forward have no toolbar buttons, as the toolbar's icons are KiCad's
and have none.  The first tab is the one that can't be closed, and there is no middle click.

A switch is worked from the canvas's right click menu, which opens or closes the contact nearest to the pointer
([`CCircuitEditor::WorkSwitchAt`]).  That is the simulation's and not an edit of the circuit: the switch's
properties say how it is drawn, and it is put back so when the circuit is simulated afresh.

Moving isn't a change to undo.  Undo and redo go through WindowLib's [`CRevealingUndo`]: a change made where the
editor is is undone at once; one made elsewhere is shown by the first press, the status bar saying "Ctrl+Z again to
undo the change in Gate in U3", and undone by the second.

## Making, renaming and moving subcircuits

Place, New Subcircuit makes an empty subcircuit with the name given and edits it, simulated on its own.  Making it
is a change in the project, made in the new subcircuit, so undo takes it away at once ([`CCircuitEditor::NewCircuit`]).
It is made in the file of the circuit edited, so one made while in an included circuit is private to that file.

Edit, Rename Subcircuit (Shift+F6, as IntelliJ's Rename) asks for a subcircuit's new name in a dialog, its name
filled in and selected.  What it renames follows the keys, as IntelliJ's does in its Project view: the Subcircuits
tree's selected subcircuit while the tree has the keys, else the circuit edited.  The Subcircuits tree's menu and a
tab's menu have it too, for the node or the tab's circuit ([`CLogicimWindowContent::GetRenameTarget`]).  Any circuit
can be renamed, Main too.  A name that won't do (none, or another circuit's of its file) keeps the dialog open with the reason
under the name ([`CCircuitViews::CanRename`]).

The rename is a change in the project ([`CCircuitEditor::RenameCircuit`]).  Its instances take the new name and are
laid out again for it, their wires routed to where their pins have gone, as when they're moved
([Circuits, paths and simulations](design.md#circuits-paths-and-simulations)).  A wire that ends on nothing, or on
another of the instances, comes off.

Place, Add Subcircuit from File includes another project's file ([Included files](design.md#included-files)) and gives
its main circuit to the pointer to be placed ([`CLogicimWindowContent::AddSubcircuitFromFile`]).  Included while in an
included circuit, it is that circuit's file that includes it.

A machine is made of boards added this way and a Plug, from the Wiring library, for each two connectors.  A plug placed is
between nothing until its From and To properties are chosen, from every connector of every board in the circuit
([Machines and plugs](design.md#machines-and-plugs)).

Edit, Move Subcircuit to its Own File, also in the Subcircuits tree's menu and a tab's, does the opposite
([`CLogicimWindowContent::MoveSubcircuitToFile`]).  It takes the circuits the subcircuit uses with it, and a copy of any
that something else in the project uses as well.  The file is written when the project is saved.  A file's main circuit
can't be moved out of it.

Remove Included File, in the same three menus, takes the subcircuit's file out of the project with all its instances
([`CLogicimWindowContent::RemoveInclude`]).  It doesn't ask, as undo brings them back, and the file itself isn't touched.
It is for a file the project includes itself, not one that only an included file includes.

The tabs, Back and Forward's places and the subcircuit's Place command are outside the project, so the window
follows a circuit renamed or moved itself.  The Place command keeps the project's keys, so the subcircuit's shortcuts
follow it.  Undo can't put back names outside the project either.  So before any of these the window keeps the
circuits' keys ([`CLogicimWindowContent::RecordCircuitNames`]), and after it asks what each is now
([`CCircuitViews::FollowKey`]), before the tabs check their circuits are still there.  The editor does the same for the
place it undoes to ([`CCircuitEditor::Undo`]).

## KiCad import

An import reads KiCad's own settings for this machine: its path variables and its global symbol library table
([`CLogicimCircuit::BeginImportKicadSchematic`]).  It builds its boards' circuits on the window's thread, then lays
them out on a pool of threads (see [KiCad import](design.md#kicad-import)).  Meanwhile a progress dialog ([`CProgressDialog`]), and only it, says which board
and step it is on; its Cancel gives the import up, each circuit stopping at its next step, and leaves the project as
it was.

Each board drawn on the schematic is in a file of its own, and the project is the schematic's
([A file for each board](design.md#a-file-for-each-board)).  Nothing is written until the project is saved; if the
schematic isn't under a `#!text Kicad` folder, Save asks where.  Importing a board whose LogiCim file is there opens the
file.

A project that is loaded or imported tells which of its boards aren't as KiCad has them now: the schematic has changed
or gone, or an older LogiCim converted it ([`CLogicimWindowContent::ShowKicadChanges`]).  They stay as they are until
they are converted again:

- File, Convert Again from KiCad converts the board whose circuit is shown.  Undo takes it back, and Save writes it.
- File, Convert Folder Again from KiCad converts every board under a folder and writes the files.  It leaves those
  changed in LogiCim and those whose schematic has gone, and lists them.  The project is loaded again if it uses any.

An import that loads tells which boards drawn on the schematic aren't whole in the project, and why, and which chips
are of a family with no timings ([`CLogicimCircuit::GetImportFaults`], see [KiCad import](design.md#kicad-import)): a
message dialog lists each kind of fault with how many have it, the first three of them and a count of the rest
([`CLogicimWindowContent::ImportKicadSchematic`]).  With no window shown, as in a scripted check, the same lines are
printed after `Import faults:`, for an import cancelled too, as the faults are known once its circuits are built.
An import with no fault says nothing.

`#!text LogiCim --decode <board.kicad_sch>` (on Linux, run from `LogiCim/LogiCim` for its resources) opens no
window: it simulates the board's address decode ([`CKicadSchemLogicimDecode`], see
[KiCad import](design.md#kicad-import)) and prints each chip select's address ranges in each mode, a line each.  The
website's build checks the HCP65's memory map pages against the HCP65 MPU Address Decode board's.

## Faults

Check, Check for Faults checks the schematics the project was converted from
([Checking the wiring](design.md#checking-the-wiring)) and lists their faults in the Faults tool window, each under
its schematic, with the places it is at if it isn't at all of them ([`CLogicimWindowContent::ListFaults`]).  After them
are those that are marked, the marks on no fault, the timing the tests couldn't tell of, the data that a reset leaves as
it powered up, the chips that never switched and the parts whose pins weren't checked.  A click on a fault goes to its
part, in the board it is on.  If the Faults tool window can be seen as a project is loaded, the project is checked then.

The tests of the project's files are run for the faults that only show then, each file as it was last saved.  So save
first to have a new test count.

Mark Fault as Recorded, Mark as Not a Fault and Remove Fault's Mark are for the fault selected there, in the Check menu
and in the window's own.  The first two ask for its number in the Faults file, or why it isn't one.  Undo takes a mark
back, and Save writes it to the file of the board the fault is on ([`CLogicimWindowContent::MarkFault`]).

Check, Check Folder for Faults checks the schematic of every LogiCim file under a folder, those changed in LogiCim
too, and the machines there, and writes the faults and their marks to a text file.  It ends with the schematics that
couldn't be read and how many of the tests passed.  The HCP65's take two and a half minutes, most of it the nine
machines' test programs (2026-12-24).

## Tests

The Tests tool window has the tests of the circuit that's simulated ([Testing a circuit](design.md#testing-a-circuit)),
one of them as a table to edit and run ([`CLogicimTestPane`]).  New Test starts one with a column for each of the
circuit's pins and buses.  A column can also be of pins inside a circuit in it, `#!text U2/A0..A15`.  A test's cells
are typed in place, Delete empties one, and what can't be read is said under the table.  The Test menu, and the table's
own, add and remove rows and columns, and a column's voltage is asked for with its pins.  Undo takes each change
back.

Beside the table are the parts that the test can have otherwise than they're drawn, those of the circuits inside too: the
file that a memory or programmable logic holds, by its path from the test's folder, and how long a reset or a debounce
lasts, in nanoseconds.  An empty one is as it's drawn.  They are typed in place or emptied with Delete, and Browse chooses
the file, and the bar between the two is dragged to share the room out.  A part the test has and the circuit hasn't is there too, for Delete to take away.

Run Test runs the whole table, Run Next Row one more row, and Run to Row up to the one selected.  A test runs in the
window's ticks in place of the simulation's own running ([`CLogicimWindowContent::TickTest`]), so it can be watched and
stopped.  The number of a row that passed is green.  One that failed is red, with each wrong cell saying what it was
and what it should be, as "5B, not 5A", and the line under the table saying all of it for the row selected.  The
circuit stays as the last row run left it, to look inside.  Changing the test or the circuit, or Stop Test, ends it.

Test, Run Folder's Tests runs the tests of every LogiCim file under a folder and writes how each went to a text file
([`CLogicimWindowContent::RunFolderTests`]).

## Checks

[`LogiCim/Checks/LogicimChecks.py`] runs LogiCim with steps in `#!text LOGICIM_CHECK` ([`CLogicimApp::Check`]), which
it runs once the window is set up, without showing it, and checks what they print: the panes, the trees, places, tabs,
Back and Forward, Go To, the keymap, making and renaming a subcircuit, closing with changes, switches, faults, tests, the
dock layout.  A scripted run uses none of the user's files unless their variables name them: the user's own aren't what's
checked.

[`LogiCim/Checks/BoardSurvey.py`] imports each of the HCP65's boards that draws boards, the schematics under
`HCP65/Kicad/Computer` in the repository beside this one, and fails a board whose import says a board drawn on it
isn't whole ([KiCad import](#kicad-import)).  It uses the `cancelimport:` step, which builds every board's circuit
and lays none out, so twenty boards take about two minutes.  Unlike the checks it reads this machine's KiCad
settings, as any import does: KiCad's `_658_COMPUTER_` path variable is to be the HCP65 repository and its global
symbol library table is to have the libraries of `HCP65/Kicad/Symbols`.

| Variable | Does |
|---|---|
| `#!text LOGICIM_CHECK` | The check steps, comma separated. |
| `#!text LOGICIM_IMPORT` | A KiCad schematic imported once the window is laid out, zoomed to fit. |
| `#!text LOGICIM_VIEW` | `#!text x,y,size`: after the import, show that square of grid units instead. |
| `#!text LOGICIM_SNAPSHOT`, `#!text LOGICIM_SNAPSHOT_TICKS` | Save the window as a PNG after that many ticks (60) and close. |
| `#!text LOGICIM_VERIFY_REDRAW` | Check each partial paint against drawing the whole window. |
| `#!text LOGICIM_KEYMAP_EDITS`, `#!text LOGICIM_CHOOSER_EDITS` | What the `#!text keymap` step does on Settings' Keymap, and the `#!text chooser` step with the component chooser's shortcut. |
| `#!text LOGICIM_SETTINGS`, `#!text LOGICIM_RECENT`, `#!text LOGICIM_LAYOUT`, `#!text LOGICIM_KEYMAP` | Where the user's files are. |

## WindowLib port

The goal: a C++ WindowLib version of Logicim's interface in IntelliJ IDEA's style rather than Logicim's KiCad style.
The target: a main toolbar with a Run widget and a simulation combo; a Project tool window (the subcircuits) and a
Simulations tool window, both trees; editor tabs per subcircuit; a status bar with a breadcrumb, X, Y and zoom; real
menus with accelerators; context menus; an Add Component search popup; IntelliJ form dialogs (label and editor rows,
titled separators, Save Defaults, OK and Cancel, Control+Enter and Escape).

WindowLib lacked most of what that needed, so the gaps were listed in order: the core (timers, double clicks, key
repeat, cursors, enabled and visible flags, Tab traversal, a window keymap, the OS clipboard, many windows and
modal loops); text fields, check boxes, combo boxes, separators, a form helper and message boxes; toolbars, status
bars and tool tips; splitters, trees, tabs and tool window stripes; search popups, file choosers and menu
accelerators, disabled and check items; a shared theme; and on the canvas dashed strokes, turned text and a zoom
transform.  All of it was built, in WindowLib ([WindowLib](../libraries/windowlib/index.md)), SupportLib (turned
text) and LogicimLib (the viewport's zoom; the selection rectangle's dashes, drawn as pieces of line).  Menu items
that show a tick came last ([`CMenuItem::SetChecked`]); the Simulation menu's Power Up choices use them.

LogiCim doesn't reach the target yet.  It has one simulation and no Run widget or simulation combo; components
come from a chooser dialog rather than a search popup; and its properties dialog has no Save Defaults.
