# LogiCim Design

LogicimLib is LogiCim's circuit library: the views that draw a circuit's components and wires, the wiring that
makes a running simulation of them in MicroprocessorLib, the circuit and simulation files, and the editor.  It
draws onto SupportLib's maps and knows nothing of windows; the application ([LogiCim Application](app.md)) puts
it in a WindowLib window.  It is a library of its own, not part of MicroprocessorLib, which stays simulation only, on
BaseLib and StandardLib.

The Java version is the inspiration, not ported one to one, and looks are checked against it.  Each class says in
its header which Logicim (Java) class it is and where it does something different.

## Views

A component on a circuit is a view: a [`CComponentView`], Logicim's `#!text ComponentView`.  A view knows its
position, rotation and mirroring, its shapes and its port views ([`CPortView`], one view standing for every bit of
a bus), and makes its component in a simulation ([`CComponentView::CreateComponent`]).  The domain classes it makes
are MicroprocessorLib's ([Logic Simulation](../libraries/microprocessorlib/logic.md)).

| Views | Are |
|---|---|
| [`CAndGateView`], [`COrGateView`] (and XOR with its flag), [`CBufferView`], their NAND, NOR, XNOR and inverter kinds | Logicim's gates, any number of inputs of any width |
| [`CLogic74PackageView`], [`CLogic74UnitView`] | a real 74 series part whole, or one of its units, from the table in [`Logic74Parts.h`] |
| [`CLogicBlockView`]'s kinds: [`CRegisterView`], [`CLatchView`], [`CMultiplexerView`], [`CDecoderView`], [`CAdderView`] ... | generic chips drawn as a box of labelled pins |
| [`CMemoryView`] | a real SRAM or flash, from the table in [`MemoryParts.h`], with the file of its contents |
| [`CDTypeFlipFlopView`], [`CCounterView`], [`CClockView`], [`CConstantView`], [`CProbeView`], [`COscilloscopeView`] | Logicim's chips and instruments |
| [`CW65C816View`], [`C65C64View`] | the processors, with their registers and flags shown live |
| [`CLTC6903View`] | an oscillator set over its serial pins, a [`CChipBlockView`]: a box of one real chip's pins, of which only the layout can be chosen, as a W65C816's can |
| [`CPeripheralView`] | a W65C22S, a TL16C550D, a BQ4802LY, a MAX232E or an AS4C32M8SA, each a row of [`SPeripheralPart`], and a [`CChipBlockView`] |
| [`CProgrammableLogicView`], [`CSDCardView`] | an ATF16V8, with the JEDEC file it's programmed from as its contents, and an SD card's socket, with the card in it as its; each a [`CContentsChipView`] |
| [`CPositivePowerView`], [`CGroundView`], [`CPinView`] | supplies (on at start or not, a rise time), and a subcircuit's pins |
| [`CRegulatorView`] | a voltage regulator: a three pin box, an upside down tombstone; its IN, OUT and GND wired like any chip's pins; its voltage, dropout and part |
| [`CResetSupervisorView`] | a power-on reset supervisor, a DS1813: its RST, its trip voltage and reset time |
| [`CPullView`] | a pull-up or pull-down: a resistor to a supply bar or a ground symbol, on a rail or with a supply of its own, its net's capacitance carried for its release curve; a trace that only pulls hold is drawn fainter |
| [`CRCFilterView`], [`CAnalogComparatorView`] | an RC element (a resistor into a capacitor to ground, a diode across the resistor if it has one, its time constant shown; no power) and an analog comparator, a MAX9010 |
| [`CContactSwitchView`] | a button, a toggle or a DIP switch: up to 16 contacts, each drawn open or closed |
| [`CSwitchDebouncerView`] | a switch debouncer, a MAX6816, and how long its input must hold still |
| [`CPowerSwitchView`] | a low side power switch, a BV1LB150: its drain is joined to its source while its input is high |
| [`CSegmentDisplayView`] | up to four digits of seven or fourteen segments with their dots, common cathode or common anode, lit as the simulation lights them |
| [`CSplitterView`], [`CTunnelView`], [`CLabelView`] | wiring that makes no component, and text |
| [`CSubcircuitInstanceView`] | an instance of another circuit of the project, or of an included file's main circuit |
| [`CPlugView`] | two boards plugged together by their connectors ([Machines and plugs](#machines-and-plugs)) |

A part with no supply pins, a switch, a display or an RC element, is a [`CUnpoweredView`].

A switch is worked and a display is seen, neither through a pin, so a view says how many bits of that it has
([`CComponentView::NumPanelBits`]), reads them from the simulation and, if it is a switch, sets them.  The application's
menu and a test's columns both use these.

A wire is a [`CTraceView`]: one straight horizontal or vertical piece between grid points, kept as Logicim keeps
them, merged along each other and split where one ends on another or on a port.

[`CComponentView::GetProperties`] and [`CComponentView::InitFromProperties`] stand in for Logicim's reflection:
each view lists its own properties ([`CComponentProperties`]), and a properties dialog's answer makes a new view
that replaces the old one.  [`CComponentView::InitPlaced`] sets up a view placed new, as Logicim's
`#!text createInitialProperties` does (the LVC family, implicit power, two inputs on a gate, the next free
reference).  The editor's choosers list what can be placed from the libraries in
[`ComponentLibraries.h`].  A chip's family is its part's ([`CIntegratedCircuitView::GetPartType`],
[`CFamilyVoltageConfigurationStore::GetPart`]): a Schmitt trigger 74 series part, a 74LVC14 or 74LVC1G17, reads its
inputs at its VT- and VT+.  A chip that is of no logic family, a W65C816, an LTC6903,
a peripheral or a memory, has its part's own
levels whatever its family, so its family isn't one of its properties ([`CIntegratedCircuitView::HasFamily`]); it is
still saved with one, as every chip is.

### Memories

A [`CMemoryView`] is an SRAM or a flash known by its part number and speed, whatever its package
([`FindMemoryPart`]), with its datasheet's size, times and levels.  Its address and data are each one port, or a pin
for each bit by its Single Pins property.  A datasheet gives no output slew, so it is LVC's.  How it behaves is
[`CMemoryChip`]'s.

Its contents are a file, its Contents property, read each time it is simulated.  A file that can't be read is an error,
and the memory is as it would be with none: a flash is all $FF, an SRAM what it powers up as.  The view keeps the file's
full path, so undo and a circuit saved somewhere else find it; a saved circuit has it from its own folder, so a project
can be moved ([`CComponentView::ChangeFilePaths`]).  In an included file it is from that file's folder.  A saved simulation has only the bytes written since, never the
file's.

### Bounding boxes and text

A view's bounding box is its shapes and ports, never its text, so a component's size doesn't depend on the font it's
drawn with.  Logicim measured labels into the box (`#!text TextView`'s measuring), so its components changed size with
the font.  A view Logicim sized to its text (a constant as long as its widest value, a tunnel as long as its name, a
subcircuit instance's box) measures the text once when it's made, and the box is saved with it
([`CComponentView::SaveXMLBox`]), so a loaded circuit keeps its layout whatever fonts draw it.
[`CComponentView::GetImportBoundingBox`] is the box of everything a view draws, text included, measured by painting
it; the KiCad importer places and routes with it.

### Where views differ from Logicim's

- A splitter maps bit b of its bus to the end its split indices say, in order.  Logicim paired bits by port name,
  which only matched for indices in order.
- A clock with an inverse output keeps its wave in the middle of its box; Logicim's moved off it facing North or
  South.
- Any port can have a clock notch ([`CPortView::SetClock`]), drawn as Logicim draws it on subcircuit pins; Logicim
  never drew it on chips.
- The 65C64 view ([`C65C64View`]) has no Java original.
- Tunnels match their names with case, without the spaces around them; Logicim ignores case.

## Circuits, paths and simulations

A [`CCircuitView`] is one circuit's views and wires, which it owns, named by its type name.  A project's circuits
are a [`CCircuitViews`]: any of them can be simulated on its own and placed in the others as instances.

A circuit is renamed with [`CCircuitViews::Rename`], which refuses an empty name or another circuit's of its file
([`CCircuitViews::CanRename`]).  Its instances take the new name ([`CSubcircuitInstanceView::FollowTypeName`]).
The editor's rename ([`CCircuitEditor::RenameCircuit`]) is a change undo takes back, and renames the simulation if
the circuit is its top.

An instance's box is measured from the names it draws, so a new name can change it and move its pins.  The editor
lays out again each instance whose box changes ([`CSubcircuitInstanceView::LayoutChanged`]), in every circuit, and
routes its wires to where its pins have gone, as a move routes a moved component's
([`CCircuitEditor::LayOutInstancesIn`]):

- Each pin's lead, its wires as far as a junction or another component's port, is routed again from where the pin
  is now to where the lead went.
- A lead the router can't route is wired straight there instead, along and then across, which may cross other
  wires.
- Wires that end on nothing, or on another instance being laid out, are left where they were and come off.

The simulation keeps running: the pins haven't changed, so the instance keeps its simulated ports, and the
simulations are rewired for the new wires.

A circuit used in several places has one set of views and a component of each per use, as in Logicim.  A
[`CViewPath`] is one use: the top circuit, then each instance down to the circuit.  A view keeps the component it
made, and a port view or wire its ports or traces, for each view path and circuit simulation it is in
([`CViewPathPointers`]).  The paths belong to a [`CViewPaths`], made as they're asked for; a subcircuit can't be
inside itself.  A path is written for places and files as [`InstancePath.h`] has it, each step an
instance's index and name (`#!text 1:U2/1:U3`), so it still finds its instance after other components come and go.  A
person can write the names alone (`#!text U2/U3`), as a circuit's tests have them.

[`CCircuitView::CreateSimulation`] makes each view's component for the path, and those of the subcircuits through
their instances, starts the simulation, and only then connects the ports, live, as Logicim's reset does.  Connecting
before the start lost a supply wired to a gate's input: gates act only on transitions.  Without starting, it wires
them for a saved simulation to be loaded into.

[`CCircuitWiring`] finds the nets, Logicim's `#!text WireListFinder`, in two steps over every level of the path.
Wires, port views, tunnels of one name and the port view of each instance's pin with the pin's inside are joined
into nets, each a bus as wide as its widest port view.  Then the bits that components join (a splitter joins each
bit of its bus to its bit of an end, [`CComponentView::GetBitJoins`]) are joined, and each set of joined bits gets
one trace ([`CTrace`]).  A signal through a subcircuit's pin is one trace on both sides.  Both steps are
union-finds ([`CUnionFind`]).

A chip's power ports are hidden, and it gets its own supply at its implied VCC, unless it is on power rails
([`CIntegratedCircuitView::SetPowerRails`]): its hidden VCC and GND port views ([`CPortView::SetHidden`]) then join
only the nets of the rails' names, as tunnels of those names would.  A supply on a rail
([`CPowerSourceView::SetRail`]) joins its rail's nets wherever it is, as KiCad's power symbols do, so imported boards'
chips power up from their rails as the rails ramp.  Only a regulator's OUT is on its rail: its IN and GND join only
what they are wired to, and it is on while its GND is at 0V and its IN is at its voltage plus its dropout.  A
regulator has no hidden pins, so the supply it is wired to is always drawn.

A chip with two supplies ([`CIntegratedCircuitView::HasTwoSupplies`]), a transceiver translating between 5V and 3.3V,
has a second of each for its VCC(B), which powers its B side: an implied VCC, a rail and, when its power ports are
drawn, a port.

Editing a simulated circuit keeps it running: added views' components are made in every simulation of every path
through the circuit and started ([`CCircuitView::CreateComponents`]), removed ones taken out
([`CCircuitView::DestroyComponent`]), and the simulation wired again ([`CCircuitWiring::Rewire`]), so components
that didn't move keep their state.  Views being dragged are detached ([`CCircuitWiring::SetDetached`]): they join
nothing, their components stay in the simulation.

## Included files

A project can include other projects' files: `#!text <Include file="Boards/Clock.xml"/>`, a path from its own folder.
Each file's main circuit is then a subcircuit of the project, placed, entered and simulated like any other.  It is what
a board's sub-boards are, so one that several boards use is kept once.  An included file is a project itself, and opens
on its own.  Its main circuit is its first, unless its `#!text main` attribute names another.

[`CCircuitViews`] holds the circuits of every file, each file an [`SProjectFile`], the project's own first.  A file
reached by two routes is read once.  One that would include itself, straight or through others, is refused.

A circuit's type name is only its own within its file, so two files can each have a "Cell".  A circuit is found by its
key ([`CCircuitView::GetKey`]): its type name in the project's own file, and its file's full path and its type name in
another.  Places, tabs and the editor go by keys.  Only a file's main circuit can be placed outside it
([`CCircuitViews::CanPlace`]).  An instance refers to the file, not to the circuit's name, so the circuit can be
renamed.

An included file can change while the project isn't open, so an instance of one is saved with its pins
([`CCircuitView::SavePinsXML`]) and the project with a hash of the included circuits.  When it is opened:

- An instance whose box or pins aren't what they were is laid out again and its wires routed to its pins, matched by
  name ([`CCircuitEditor::LayOutChangedInstances`]).  That doesn't count as a change to a board converted from KiCad.
- A pin that has gone is told ([`CCircuitViews::GetMessages`]), and its wires are left where they were.
- A saved simulation is started afresh if any of the included circuits changed.
- If the circuit it was left at has gone, it opens at its own main circuit.
- A file that isn't there, or can't be read, is told.  Its main circuit is then empty but for the pins the instance was
  saved with, and it is never written.

Changing an included circuit changes it everywhere it is used.  [`CCircuitEditor::Save`] writes the included files
whose circuits aren't as the files have them, and then the project's own.  A file that something else has written since
it was read is only written if the caller says so ([`CCircuitEditor::GetChangedFiles`]).  Undo's snapshots hold the
circuits of every file, so undo works across them, and undoing past a save makes the file one to write again.

A file that nothing in the project is an instance of any more isn't written with it, so it is gone when the project is
next loaded.  [`CCircuitEditor::RemoveInclude`] takes one out at once, with every instance of it in the project's own
circuits.  A file that another included file uses too stays for that one.

A subcircuit is moved to a file of its own by [`CCircuitEditor::MoveCircuitToFile`].  Which circuits a file has decides
which views are simulated where, so the project is loaded again with it moved, as an undo is, and simulates on.

A file has nothing of the projects that include it: what its circuits' signals and memories hold in one is saved with
that project's simulation.

## Machines and plugs

A machine is a project that includes boards and plugs them together.  A plug ([`CPlugView`]) names two boards beside it
and a connector on each, and joins each pin of the one to the pin of the same number of the other, so two boards take a
plug for each connector rather than a wire for each of its 98 pins.  It is drawn as a box with its two ends, "Memory
Board: J1" over "Mainboard Small: DEV18", and a thick line to each board.

What a plug can go to on a board ([`GetBoardConnectors`]) is either of:

- a connector it was converted from KiCad with.  Its pins are the board's own, and each circuit pin says which connector
  pins it stands for;
- a socket on it: an instance of a subcircuit that is only pins, named by their numbers, which is what an edge
  connector's symbol is imported as ([`IsSocket`]).  Its pins aren't the board's, so a mainboard's instance doesn't
  have every line of every socket on it.

[`CCircuitWiring`] joins a plug's pins as it joins an instance's pins with their insides, in the level of the board, or
of the socket in it.  A connector's pin that is on a supply has no circuit pin and joins nothing: each board has
supplies of its own.

A plug whose board, connector or a pin of it isn't there joins what is left, and says so when the project is loaded
([`CPlugView::AppendFault`]).  A board given another name keeps its plugs, unless another board has the name it had
([`CCircuitEditor::FollowBoardName`]).

The computer's machines are in `HCP65/LogiCim/Machines`.

## Drawing

Circuits are drawn into SupportLib's maps ([Images and Maps](../libraries/supportlib/images.md#maps)): shapes into
a [`CGeometryMap`], text as glyph sprites into a [`CSpriteMap`] blitted over it.

| Class | Does |
|---|---|
| [`CCircuitViewport`] | Where the grid is on the screen: a grid unit is ten pixels at zoom one, grid 0, 0 in the centre, zoom 0.2 to 6.  Screen points are pixel centres and aren't rounded to whole pixels as Logicim's are. |
| [`CComponentShapes`] | A view's shapes in its own grid space, facing East: lines, polygons, arcs, circles and text, changed through their index. |
| [`CCircuitPainter`] | Turns and moves the shapes ([`CCircuitPainter::SetTransform`]), puts them through the viewport into the maps; arcs are flattened to 0.1 pixel. |
| [`CCircuitColours`] | Logicim's colours: voltages 0 to 20 volts in tenths (Logicim's to 5V, then stretched to yellow at 18V for the boards' 12V and 18V rails, slightly pink at 20V; a short's colour stops at 7V), the background and grid.  [`CCircuitColours::InitLogicim`] is Logicim's light editor, [`CCircuitColours::InitDark`] (the application's) sits on IntelliJ's dark editor. |
| [`CCircuitFonts`] | Liberation Sans regular and bold and Liberation Mono, Logicim's faces, as SupportLib font families: each size and turn rasterised when first drawn. |
| [`CCircuitGrid`] | Logicim's point grid as tiles of one row of dots each, pixel for pixel as drawing the dots. |
| [`CComponentSpriteCache`] | Components' shapes rasterised once and blitted after. |

A component is drawn facing East (its output to the right) and turned about its position; mirroring is top to bottom
before turning, so the eight ways a component can lie are a rotation and a mirror ([`Rotation.h`]); North
is up.  Text keeps upright: across when the component faces East or West, down when North or South.  Circuit text is
KiCad's markup ([`CCircuitTextMarkupParser`]: `#!text ~{...}` overlined, `#!text _{...}` and `#!text ^{...}` sub and
superscript); overlines are rectangles in the geometry map.  Zoomed text sizes round to whole pixels.

Circuit text and KiCad positions are worked out the same in every build.  Optimised builds' `#!text /fp:fast` once
turned a divide by 10 into a multiply by 0.1, so a tunnel's box, and a KiCad import's layout, differed between
Release and Debug in the last digit.

The sprite cache keys a component's sprite by the bytes of what it painted: the same shapes, colours, rotation,
zoom and position within a pixel paint the same pixels, so components that look alike share a sprite, and a shape
that changes (a clock's wave colour) is another.  Text and ports, which change as the circuit runs, are drawn every
paint.  Sprites are packed on atlas pages and kept at every zoom, so zooming back is free; past the cache's size
(64 MB by default) the least recently used page is reused, never one drawn from this frame.  A component's memo
([`SComponentSpriteMemo`]) finds its sprite again without painting while its state hasn't changed.

With the sprites and the grid's tiles, a frame costs little more than copying its components.  On a 990 pixel wide
canvas, grid tiles 256 pixels wide drew within 2% of tiles the canvas' width, the narrowest that did (64 pixels took
10% longer).

## Files

Circuits are XML written by BaseLib's [`CXMLWriter`] and read with its parser, a format of LogiCim's own with SaveXML
and LoadXML on the objects, not Java's reflective `#!text .logic` data objects: a `#!text <Logicim version="2">` root
holding a `#!text <Circuits>` element (a project) or one `#!text <Circuit>`, and optionally a `#!text <Simulation>`
([`CircuitFile.h`]).  A view saves itself as an element named by [`CComponentView::GetXMLName`] with its
properties as attributes; [`CComponentView::LoadXML`] is called on a view allocated by [`NewComponentView`] but not
initialised, reads the attributes and initialises itself, and a view that fails is freed without Kill.  A wire is a
`#!text <Trace>`.  An instance loaded knows only its subcircuit's type name; the circuits are joined up once all are
read.  The editor adds an `#!text <Editor>` element (see below).  A project's `#!text <Circuits>` has `#!text powerUp`
and `#!text powerUpSeed` attributes when its chips don't power up at Zero ([`CCircuitViews::SetPowerUp`]); the editor
gives them to each simulation it makes.

A running simulation is saved beside the circuit ([`SimulationStateXML.h`]): the timeline's times, then for
each component the state of the component its view made, then the same for each instance's path.  The view picks the
helper ([`CComponentView::GetComponentStateXML`]): [`CIntegratedCircuitStateXML`] saves a chip's pending events and
each port's output and events; [`CPowerSourceStateXML`] a supply's switch when it isn't simply on; and
[`CPassiveStateXML`] nothing.  What a chip remembers it saves itself ([`CIntegratedCircuit::SaveXML`], in an element
[`CIntegratedCircuit::GetStateXMLName`] names), the processors their whole core, as a plain state struct rather than
through an accessor for each field; the event and component helpers stay in LogicimLib.  Events
([`EventXML.h`]) are saved with their time and ID, and loaded in time then ID order so each time's events
run in the order they did.  Wires keep no state: their traces are made again from the views.  A circuit loaded with no
saved simulation is started afresh.

## Editor

[`CCircuitEditor`] edits a project's circuits while one of them is simulated, Logicim's `#!text CircuitEditor`: it
owns the circuits and the simulation, and the pointer is given to it in grid space.  An edit in progress is a
[`CStatefulEdit`]: a selection rectangle ([`CSelectionEdit`]), a wire pulled from a port ([`CWirePullEdit`]), a
move ([`CMoveComponentsEdit`]), a placement.

- A wire pulled from one component's port and released on another's is routed around the components
  ([`CTraceAutoConnector`]) rather than drawn as pulled.
- Dragged on their own, components come off their wires and join whatever they land on.  Dragged with Control, or
  turned or flipped, they stay connected: each moved port's lead (its wires to the next junction or port) is lifted
  and routed again at each step, and each moved wire's end is joined back by new wire.  Logicim has neither.
- Turning and flipping act on what is moving or being placed, else the component under the pointer, else the
  selection, about the pointer.
- A subcircuit instance can be entered, as KiCad enters a sheet: the editor then edits that circuit as it is
  simulated inside the instance, and its edits are to every instance of it.  After an edit, every instance of a
  circuit whose pins changed is laid out again ([`CCircuitEditor::UpdateInstancePins`]).
- A saved project is the circuits file with an `#!text <Editor>` element: the circuit edited, the rotation new
  components are placed with, the selection, and an application's tabs ([`SCircuitPlace`]), which undo leaves
  alone.

[`CTraceAutoConnector`] routes horizontal and vertical wires over the grid, charging for length, turns, crossings,
running beside a component or another net's wire, and turning away from a hint.  A route may cross another net's
wire but never run along it, turn or end on it, or pass over another net's port.  The connections between the same
two components (a bus) are a run, routed together with their bends stepped into a stair.  A connection that can't
be routed is tried again through the other nets' new wires; those nets are ripped up and routed again, and one that
still can't is left unconnected.  Where other wires are in its way the router gives the place
([`CTraceAutoConnector::GetBlockedPlace`]): there are more wires than room there, which no routing cures, and whoever
placed the components can make room and connect again.

A search ends at any wire already joined to its target.  Each cell holds which neighbours its wire goes on into, as two
wires of a net can end in cells beside each other and not be joined.

A search that has no way to its goal would go over nearly the whole grid before it knew.  A connection is nearly
always shut out close to its goal, so a search that has gone on for a while looks back from the goal
([`CTraceAutoConnector::IsShutOut`]) and gives up if that soon runs out.  This changes no route, and took the
Processor Board's layout from 152 s to 17 s.

Undo is Logicim's: after each change the whole project, simulation and all, is saved onto BaseLib's [`CUndoStack`],
and undoing loads one again.  A change only to the selection is skipped by Undo and Redo, not by stepping.  Moving
(another circuit, an instance, a tab) isn't a change: each snapshot remembers where its change was made
([`CCircuitEditor::GetUndoPlace`]), and undo goes back there.  The editor tells a [`CCircuitEditorListener`] after
each change and each undo or redo.

## KiCad import

KicadImporterLib makes LogiCim circuits from KiCad schematics read by CommonLibraries' KicadLib.
[`CKicadSchemLogicimConverter`] makes one sheet's circuit.  Each symbol becomes the components LogiCim has for it:

- a real 74 series part: a 74 series package or units, as KiCad draws it; a unit with only its power pins on it, as
  a 74LVC16373's third is, is no component;
- a memory there is a model for: one, with its contents;
- an oscillator whose part number gives its frequency ([`GetKicadSchemOscillatorFrequency`]): a clock, with an enable if
  the symbol has a pin for it that isn't drawn as unconnected;
- a W65C816S, an LTC6903, a peripheral, an ATF16V8 or an SD card's socket ([`GetKicadSchemChipKind`]): that chip;
- any other 74 series gate or flip flop: generic ones;
- a power symbol: a supply;
- a board's edge connector: the circuit's pins;
- a hierarchical sheet: an instance of the circuit made from its file;
- any other symbol: an instance of an empty placeholder circuit with its pins, to be filled in later.

Power flags, test points and the like are left out, and resistors and capacitors aren't drawn.

A 74 series package that isn't gates, or a memory, has its pins on the sides and in the order the schematic's symbol has them, with
the same gaps, so an imported chip reads as it does in KiCad.  The symbol decides rather than the part, as one part's
symbols differ: a 74LVC245's has its A side on the left or on the right.  The package keeps them as its pin layout
([`CLogicBlockView`]), saved as its `pinLayout`.  A package placed in LogiCim has none, and its kind's own order.
Power pins aren't drawn.  A block has no pins above or below it, so a symbol with some there and a side with none, as a
memory's data is below it, has them up that side in their order round the symbol, which keeps their wires from
crossing ([`SKicadSchemPinSides`]).  If both sides have pins, those below it (a W65C816S's data) go under the ones on
the side with fewer.  Any other symbol with pins above or below it keeps the kind's order.

A symbol's pins are matched to the package's by their labels.  A symbol that numbers its bits from 1 where the
package's are from 0 (a 74LCX540's A1 to A8) has each one lower ([`GetKicadSchemZeroBasedLabel`]), and a 74LVC543's
enables go by either of their names, LEA or LEAB ([`GetKicadSchemPinLabelAlias`]).  Two pins
on one port don't match.  A small part (a 74LVC1G125) has a
row of its own in [`Logic74Parts.h`]'s table unless it is gates or flip flops of the bigger part's.

A chip's model may not have all of its pins ([`IsKicadSchemUnmodelledPin`]): a MAX232E's are without its charge pump's,
and a BQ4802LY's without its crystal's, battery's and watchdog's.  Those are left out, as power pins are, so what is
wired to them isn't checked.

A bus switch is a 74 series part too, though most aren't numbered with a 74 ([`FindLogic74BareFamily`]): PI3B3251,
QS3253, LSF0204, and CBT3244 with or without it.  How it joins the two sides is [`CBusSwitch`]'s.  An LSF0204's REFA and
REFB pins are its two supplies, its levels' reference on each side.

A 74HCT193, 74HCT4040, 74HC590, 74LVC595 and CD74HCT40105 are the counters, shift register and FIFO of
MicroprocessorLib ([`CUpDownCounter`], [`CRippleCounter`], [`CStorageRegister`], [`CFifo`]).  The 74HC590's and
74LVC595's outputs are one 8 bit port, as a register's are.

A register, latch, buffer or transceiver of 8 or 16 bits placed in LogiCim (a 74LVC273, a 74LVC245, a 74LVC16373) has
each side of each 8 bits as one 8 bit port, as it's more often between two buses than eight flip flops or gates
([`LBF_Buses`], in the part's row).  Its Single Pins property gives it a pin for each bit instead.  A circuit
saved before a part had buses has none saved for it, and keeps its single pins.

An imported one has the ports if every one of them is a bus's lines in order, and a pin for each bit where the symbol
has it otherwise ([`CKicadSchemLogicimBuses::FindBusLines`]); D7 to D0 down a D0 to D7 port is not in order.  Few
schematics draw their buses, so lines that are only labelled as one (DM0 to DM7) are a bus too.  The ports on such a
bus are joined by a tunnel on each (DM\[0..7\]), and a splitter takes the bus to a tunnel for each line that something
else is on.  A port that has the bus to itself has the splitter beside it, with the tunnels where KiCad has the
labels.  [`CKicadSchemLogicimBuses::GetPortLine`] is the KiCad line of a port's bit.

KicadLib reads a symbol library too, a `.kicad_sym` file: its symbols are the file's library symbols, named without
the library, `#!text Audio_Clock` where a schematic's copy is `#!text HCP65:Audio_Clock`
([`CKicadSchemFile::IsLibrary`]).  [`CKicadSymbolLibraries`] finds a symbol's library as KiCad does, by the name
before the colon of its library id, in a symbol library table: the `#!text sym-lib-table` beside the schematic the
symbol is drawn in, and then the one in KiCad's settings directory.  A library is read the first time one of its
symbols is asked for.  An entry whose path uses a variable that isn't set is passed over: KiCad's own libraries are at
`#!text ${KICAD10_SYMBOL_DIR}`, which KiCad knows without its being set anywhere.

A resistor between two nets that aren't supplies (a series termination, a network's element) joins them into one net
([`CKicadSchemLogicimConverter::JoinSeriesResistors`]).  Its labels' tunnels, and one at each of the resistor's pins,
take the name of its label-named net: the connector's side first, else the driven side's
([`CKicadSchemLogicimModel::GetNetName`]).  A resistor whose value can't be read joins, with a warning.  A net tie is
a resistor of next to nothing ([`GetKicadSchemNetTieElements`]): it joins its nets, or holds one at a supply.

An output behind a resistor of 100 ohm or more still loses to another output beyond it, though the two nets are one.
So its chip keeps the resistance ([`CIntegratedCircuitView::AddSeriesResistor`]), and the output drives through it: the
W65C816S overdrives its bank latch that way.  It needs the resistor to have one output and nothing else on that side
([`CKicadSchemLogicimConverter::AddOutputResistor`]).

A series resistor doesn't join its nets when it makes an RC filter of 1ns or more with what it drives.  That becomes
an RC element from the driven side to the other, where the resistor is
([`CKicadSchemLogicimConverter::AddRCFilters`]).  It goes one way only, so a resistor that either side could drive, as
one between two connectors, joins its nets ([`CKicadSchemLogicimConverter::GetLoadSide`]).  So does one on a net that a
three state output or a bidirectional pin drives, unless a capacitor is drawn on it: the filter would go on driving
after the pin has let go.

The filter's capacitance is that of the capacitors drawn from the net it drives to a supply, or else an estimate: each
input on the net at its family's input capacitance (PropagationTimes.csv's CI), 3pF for the net's wiring and 10pF for
each connector pin.  Resistors in parallel between the same nets are one RC, and a diode across it (anode to cathode,
[`GetKicadSchemDiodeElements`]) charges its capacitor quickly that way, through 25 ohms.

A resistor from a supply to a net that something made is on (a part, a board drawn on the sheet, a connector pin, a
socket) is a pull ([`CKicadSchemLogicimConverter::AddPulls`]).  The pull is on the supply's rail if the supply is one,
and carries its net's capacitance, all of what series resistors joined it to.  A resistor to a net that only an LED is
on is left out.  A pull whose value can't be read is 10k, with a warning.

Networks of resistors or capacitors are elements:

- a bussed network (a 4609X, a 4816P-1) is an element from each pin to its common pin, which joins no signals;
- a network numbered only (a CA0612 capacitor array) pairs its pins across the package;
- an isolated network pairs its pins by name ([`GetKicadSchemPassiveElements`]).

[`GetKicadSchemResistance`] and [`GetKicadSchemCapacitance`] read every value HCP65/Kicad writes, resistor networks'
part codes too.

The supplies and the parts that make them:

- A chip whose VCC and GND nets have supplies is on those nets as power rails, its power pins hidden
  ([`CKicadSchemLogicimConverter::ApplyPowerRails`]).
- A part with two supplies has its VCC(B) on the pins its row in [`Logic74Parts.h`]'s table numbers, as symbols name
  them by their voltage or both "VCC", and is on rails only if both are.
- A voltage regulator becomes a Regulator on its output's rail, its IN, OUT and GND wired to what its pins are on,
  with its part's dropout and start-up ([`CKicadSchemLogicimConverter::AddRegulatorSupplies`]).  One whose input or
  ground has no supply stays off.  A power symbol on its output is a tunnel naming the net, not a second supply
  ([`CKicadSchemLogicimConverter::FindRegulators`]).
- A switching regulator's output is the net beyond its inductor, as the 12V Supply Board's AP63300s'
  ([`CKicadSchemLogicimConverter::AddSwitchingRegulator`]).  Its voltage is what its two feedback resistors set, or
  its output net's name's if it hasn't both ([`CKicadSchemLogicimConverter::GetFeedbackVoltage`]).  Its enable has to
  be on its input or another supply, and is taken as on, as a Regulator has none.
- A P-channel transistor whose gate a resistor holds at ground is a wire from its drain to its source, as a net tie is:
  it only stops a supply that is connected backwards ([`IsKicadSchemHeldOnTransistor`]).
- A DS1813 becomes a reset supervisor, and a MAX9010 an analog comparator ([`IsKicadSchemComparatorPart`]'s list).
- A switch becomes one with its contacts open, a MAX6816 a switch debouncer and a BV1LB150 a low side switch, and a
  segment display one that is lit as its datasheet says, whatever its symbol calls its common pin
  ([`KicadImporterLib/KicadSchemLogicimConverterSwitches.cpp`]).  Pins that a part joins inside, a display's cathodes,
  are one port, and the first that is joined to anything is its pin.
- Every supply made rises over 1ms as the simulation starts.

The boards mark supplies with labels rather than KiCad's power symbols, as KiCad's global power symbols broke a
schematic with sub-schematics.  A subnet joined to the rest of its net by labels gets a tunnel at each label.  A net a
label names as a supply gets one supply, as a power symbol would give it, beside the first such label on a part of it
that's drawn, and wired to that part; its labels' tunnels take it to the rest
([`CKicadSchemLogicimConverter::AddSupplyLabels`]).  A supply at every label instead of a tunnel, as a power symbol
on each pin would give, left too little room to route a 74573's pins beside its grounds.  A supply label is one
whose whole text is one of these ([`IsKicadSchemSupplyLabel`]):

- GND, `#!text GND_{OUT1}` and the like (0V);
- a voltage (`#!text 3.3V`, `#!text 18V`, `#!text 1.25V`);
- VCC, VCCIO or VCCINT (5V): the CPLD here is an Altera MAX 7000 series part, whose VCCINT is 5V; a MAX II
  programmer's 3.3V read as 5V is accepted.

Names like them are ordinary nets: `#!text GND_{A} EN` to `#!text GND_{D} EN` enable the Pico boards' switched
grounds `#!text GNDa` to `#!text GNDd`, and `#!text GND_{TOP}` and `#!text GND_{1}` to `#!text GND_{4}` are what they
switch.

A negative voltage (the Audio DAC's `#!text -5V`) stays an ordinary net: LogiCim's supplies are grounds and positive
supplies.

The pieces are [`CKicadSchemLogicimModel`] (the items, terminals and connections), [`CKicadSchemLogicimBuses`],
[`CKicadSchemLogicimPlacer`] (spread out from KiCad's places, lined up, moved clear, room made, dense areas exploded)
and [`CKicadSchemLogicimWiring`], which routes with [`CTraceAutoConnector`].

The components are placed as close as KiCad has them first, and spread out only if that leaves connections unrouted.
A bus's splitter stands a gap away from the component its ends go to, and that gap has a track for each of its nets
that goes somewhere else too: such a net's wire can only join there, and with too few tracks some can't be wired at
any spread, since the splitter moves with its component.  Where connections are still blocked, space is put in across
each blocked place and at each splitter with an unwired end, and the circuit is wired again, for as long as that
wires more ([`CKicadSchemLogicimPlacer::MakeRoom`]).  Every schematic in HCP65/Kicad/Computer lays out with nothing
unrouted, and with each of its nets one bit of the circuit's wiring (2026-12-23).

[`CKicadSchemBoardImporter`] imports a board with every board drawn on it, each made once as a circuit whose
instances are its symbols.  A symbol is a board if it has a Schematic field, which names the board's own schematic.
The field is looked for on the symbol as it's drawn, then on the schematic's copy of its library symbol, then on the
symbol in its library ([`CKicadSchemLogicimConverter::GetBoardField`]): a schematic keeps the copy it was drawn with,
so a field given to the library since isn't in it until KiCad updates the schematic's symbols.  Only fields are the
library's; a symbol's pins are those the schematic was drawn with.

A board's symbol has a pin for each pin of the board's connectors, and its pins are joined to the circuit's pins of
the connector pins they stand for ([`CKicadSchemBoard::NumberPins`], [`CKicadSchemBoard::GetSymbolPin`]).  A connector
with as many pins as the symbol, hidden ones too, is the symbol: pin for pin by number, whatever other connectors the
board has (its audio jack is one too).  If none has, the symbol's pins are over several connectors, as a board with a
pin header down each side is drawn, and they are numbered as a DIP's pins are, anticlockwise from the top left of
where the connectors are drawn on the board's own sheet: down the left column, then up the right.  The HCP65's boards
are drawn so.  A connector with no pins isn't counted (those boards also draw their pin headers as connectors
without pins), and the pins are numbered only if exactly one set of connectors adds up to the symbol's pins and their
pins are in two columns.  A hidden pin with something wired to it is joined too, as KiCad joins it
([`CKicadSchemLogicimConverter::AddHiddenJoinedPins`]).

A board that isn't drawn as a DIP has a Pinout field on its symbol, found as the Schematic field is, and its pins are
numbered by that instead, whatever its connectors.  The field gives the connector pins in the order of the symbol's
pins, pin 1 first, as runs of a connector's pins counting up or down: `J4 8-1, J2 1, J3 24-1, J1 1, J5 15-1`.  It
must name connectors the board has and pins they have, none twice, and as many as the symbol has pins; a field that
doesn't isn't made up for by the connectors.

A board whose pins can't be numbered is drawn with none of its pins joined, rather than joined by a guess; a board
with no connector is a placeholder.  [`CKicadSchemBoard::GetPinout`] gives the numbering as text, in the field's
form.

A memory's Contents field names the file of its contents, a flash's program, and is found as the Schematic field is:
from the schematic's folder, or by a KiCad path variable ([`CKicadSchemBoardSource::ResolvePath`]).  It is only a field
for LogiCim: KiCad does nothing with it.  An ATF16V8's names its JEDEC file.

A hierarchical sheet is made as a board is, but once for each sheet that draws its file, and its circuit is named as the
sheet ([`CKicadSchemBoardImporter::GetSheet`]): the W65C816 Opcode Display's three letters are one schematic, and each
has its own chips and flashes.  The sheet's hierarchical labels are the circuit's pins, which are on its instance where
the sheet's pins are, and a supply's has none, as the supplies are already there
([`CKicadSchemLogicimConverter::AddSheets`]).

Each use of a file has its own references, which KiCad keeps by the sheets it is reached through, and its own values
([`CKicadSchemSheetUse`]).  `${Name}` in a symbol's field is the symbol's field of that name, or else the sheet's, or
else that of the sheet it is drawn in: KiCad's own rule, so KiCad shows the same values.  The Opcode Display's flashes
have `${Contents_ABCDEFGH}` and `${Contents_JKPNML}` as their Contents, and each of its three sheets has a field of
each name.  A path is from the folder of the schematic the flash is in, not the one the sheet is drawn on.

The importer keeps what it couldn't make whole ([`CKicadSchemBoardImporter::NumFaults`],
[`EKicadSchemBoardFault`]): each board's symbol left a placeholder, because it names no schematic, its library wasn't
found to ask, its schematic isn't there or couldn't be read, it's drawn on itself or its board has no connector; and
each drawn with none of its pins joined, because its connectors or its Pinout field don't fit its pins.  A 74 series
chip whose family has no row in PropagationTimes.csv is one too, as it's simulated with LVC's timing, and so is a flash
or an ATF16V8 with no contents' file, or any memory whose file isn't there.  A sheet whose file isn't there, or is
one it's drawn in, is left out, and a sheet's pin that is a bus's, or that no label in the sheet has the name of, is joined to nothing.
Each is kept with its symbol, the board it's drawn on and what didn't fit, and
[`CKicadSchemBoardImporter::GetFaultsText`] gives them as lines, the first few of each kind and a count of the rest.
A board's symbol that names no schematic is known by its reference, B and a number, which every board's symbol in
the HCP65's libraries has and nothing else has; any other symbol with no model is a chip's placeholder and no fault.
A pin of a board on a supply or on nothing has no circuit pin, and that is no fault either.  The faults come of
building the circuits, so an import cancelled before it's laid out has them all.

A board's supplies are its own, so a pin of its connector that is on one has no circuit pin, and its file keeps the
supply's name ([`CCircuitConnector::GetSupply`]).  Where the board is drawn, a pin like that is usually on the same
supply, and nothing is drawn for it.  A socket's Present is a signal, which the board in it ties to 3.3V, so the
importer puts a 3.3V supply on it ([`CKicadSchemLogicimConverter::AddBoardSupply`]): without one the Processor Board
would find nothing in its sockets.  A net whose name says a voltage, `5V_{7}`, gets none: the host supplies the board
there, and the board's own supply would hide it if the host didn't.

### A file for each board

With [`CKicadSchemBoardImporter::SetFiles`], as LogiCim imports, each board is in a file of its own
([Included files](#included-files)): a sub-board several boards draw is one file that they include.  The file is by
where the schematic is, the same folders under `#!text LogiCim` as under `#!text Kicad`
([`GetKicadSchemBoardFile`]): `#!text Kicad/Computer/Audio/Audio Clock/Audio Clock.kicad_sch` is converted to
`#!text LogiCim/Computer/Audio/Audio Clock/Audio Clock.xml`.  Files are written only when the project is saved.  A
board whose schematic isn't under a `#!text Kicad` folder is in the file of the board that draws it.  A sheet always is.

A file that is there already is used as it is ([`CKicadSchemBoardImporter::LoadBoard`]), changed or not.  One whose
own includes have gone has those converted again first.  A file that can't be read, or wasn't converted from KiCad, is a
fault, and its symbols placeholders.

A converted file keeps what it came from ([`SCircuitSource`]), in a `#!text <Schematic>` element:

- the schematic's path from the file's folder, and a hash of it and its sheets ([`HashKicadSchematic`]), without the
  carriage returns that Git may add;
- the importer's version ([`KICAD_SCHEM_IMPORTER_VERSION`]), raised whenever a schematic would be converted to another
  circuit; a test fails until it is;
- its connectors with where their pins are drawn, so that a board that draws it can number its pins without reading the
  schematic; each of the circuit's pins says which connector pins it stands for ([`CPinView::IsConnectorPin`]);
- a hash of its circuits as converted, so that one changed since is known ([`CCircuitViews::IsEdited`]).  It is asked
  before the boards in it are given the pins they have now ([`LoadCircuitsFileAsSaved`]), as new pins there aren't a change here.

Each part also keeps the uuid of the KiCad symbol it came from ([`CComponentView::GetSchematicSymbol`]), and a chip the
number of the pin that each of its ports is there ([`CComponentView::AddSchematicPin`]).

A board can be converted again: one in the project ([`CCircuitEditor::ReplaceFiles`]), or every one under a folder that
hasn't been changed ([`FindBoardsToConvert`], [`SaveConvertedBoards`]).  A board's pins are where the symbol of it on
another board has them, and a board converted again alone has no such symbol: its pins are put where they were, found by
their connector pins ([`CCircuitViews::KeepReplaced`]), so what draws it keeps its wires.

### Layout

Building every board's circuit is quick and done on the caller's thread; laying each out is nearly all the time and
touches only its own circuit, so each is a job on a thread pool, and the result is the same file byte for byte
whichever finishes first.  The Audio Board's thirteen boards took 12.2 s before the layout went onto threads and
about 6 s after (the build wasn't recorded).  An import can be cancelled and tells a [`CKicadSchemImportProgress`]
its steps.

[`CKicadSchemLogicimDecode`] reads a board's address decode by simulating it.

The sheet's circuit is built but not laid out.  Its components are moved apart and wired by the netlist instead: a
tunnel named as its net goes on each port the converter made for a pin, label or supply.  The converter's joins are
made, and RC filters are joined too ([`CKicadSchemLogicimConverter::SetJoinFilters`]): a chip select leaves a board
through a series resistor, and the decode reads logic, not timing.  The circuit's supplies are the converter's, power
symbols' and supply labels' (a GND label ties the board's unused '138 enables low).

The board's pins on nets that only inputs read are driven through every combination: those named A and a number as
the address, and the rest as modes.  The pins on nets a part drives are read once the simulation settles; an output
neither high nor low is an error.

Each output's active addresses are written as ranges, a line each.  A range that repeats because the board doesn't
decode some address lines (a register decoded by A0 to A3 alone, repeating every 16 bytes) is one line, with how far
apart the repeats are and where they end (`LogiCim --decode`, [LogiCim Application](app.md#kicad-import)).

## Checking the wiring

The checks read the KiCad schematics, not the circuits converted from them, so what they tell is what KiCad has now.

[`CKicadSchemDesign`] is a schematic with everything drawn on it: the boards, by their connectors' pins, and the
sheets, by their labels.  Each use of a board is a place, named by the references down to it (`#!text B3/B2`), and a
net is every pin that is joined, whichever places they are at.  A part is known by its reference's letters
([`GetKicadSchemPart`]).  A connector is outside the design, where anything may be joined to it, unless it is the
connector its board is joined by.

[`CheckKicadSchematics`] checks each machine, and each schematic that none of the others draws and no machine has, as
those are checked where they are.  A board drawn in several places has the fault in some of them or in all: in all, it
is the schematic's own, and is told once; in some, it is told with the places ([`CKicadSchemFaults`]).

[`CKicadSchemSupplyCheck`] finds the faults of the supplies.  Beads, inductors, fuses, diodes and switches make one
rail of what they join, and a connector, a transistor or a regulator's output supplies it.

| Fault | Is |
|---|---|
| No supply | a chip's supply or ground pin on a rail that nothing supplies |
| Wrong supply | a supply pin on a ground, or a ground pin on a supply |
| Supplies joined | supplies of two voltages on one net |
| Two sources | two regulators' outputs on one net |

[`CKicadSchemDriverCheck`] finds what drives each net.  A pin is what its symbol says it is, unless the chip's enable
or direction is tied, by a supply or by a resistor to one: a 74LVC244 with `#!text ~{1OE}` on ground always drives
`#!text 1Y0` to `#!text 1Y3`, and a transceiver with DIR tied has inputs on one side and outputs on the other.  An input
is driven if anything on its net, or past a resistor, bead, diode, switch or transistor, can drive it.  Most of the
HCP65's buses have only drivers that can turn off, which is no fault here: whether one is read while nothing drives it
shows only when the circuit is simulated.

| Fault | Is |
|---|---|
| Not driven | an input that nothing can ever drive or pull |
| Outputs joined | two outputs on one net that are both always on |
| Output on a supply | an output that is always on, on a supply or ground it isn't at already |

A net on an open connector isn't judged, as what is plugged in may drive it.  In a machine it is: a machine is a
project with plugs ([Machines and plugs](#machines-and-plugs)), and [`GetProjectMachine`] gives its boards and plugs for
[`CKicadSchemDesign`] to join, the pins of the same number of each pair of connectors.

[`CKicadSchemNameCheck`] compares the names that two boards give the pins that join them: a board's connector and the
symbol it is drawn as, or two connectors plugged together.  Only letters, digits and a leading `#!text ~` count.  Two
names that differ are no fault, `#!text DA0` and `#!text AD0`, as people name one thing twice; a name that one side has
on one pin and the other on another is.

| Fault | Is |
|---|---|
| Signal on another pin | a signal of the board that its symbol has on another pin, or that the net of the same name is on another pin for |
| Signal left open | a signal the board needs driven, on a pin its symbol calls N.C. |
| Ground left open | a ground of one board that the other leaves open, while it joins the rest of them |
| Bits out of order | a bus that comes back as another with its bits in the opposite order or exchanged |

A bus may be turned round to make a board easier to lay out, if it is turned back.  So the bits of a place's buses are
followed: through resistors and buffers, which make one net of what they join, and through latches, multiplexers and bus
switches.  Two buses that reach other boards and carry the same bits must have them in the same order.  One that is only
between two others may be in any.  A bus's name is its net's with the last number taken out, and three bits are the
fewest that show an order.  The fault is at the bus that the board's own nets name first, so its place, and a mark on
it, are the same whatever the board is plugged into.

A bus that arrives turned round at another board and goes no further is a fault only if another of that board's buses
arrives the right way round.  One that is a board's only bus isn't told of, so a register read backwards is left for the
simulation to find.

[`CKicadSchemLevelCheck`] follows the voltages.  What a part works at and may be given is in its row of the datasheets'
table ([Datasheets](../libraries/microprocessorlib/logic.md#datasheets)); a 74 series part's levels are its family's, as
the simulation has them.

| Fault | Is |
|---|---|
| Supply out of range | a supply that is less or more than the part works at |
| High too low | a high that is less than the input is sure to take as one: 3.3V into a W65C816S at 5V, which needs 4V |
| High too high | a high that is more than the input may have: 5V into a 3.3V flash |
| Pull-up too low | a pull-up to a supply that is less than its net's high, which feeds the supply: 5V into one to 3.3V |

Each chip is told of once, at its first pin.  A net's highs are its outputs', a supply's it is tied to or a pull-up's.
A series resistor of up to 330 ohm passes a high on, as a larger one may be half of a divider, and a bus switch passes
no more than its family's high.  A TTL output, such as an ABT's at 5V, is taken to reach 3.6V with nothing to drive,
which a 3.3V part's input may just have.  Its datasheet gives no maximum, so whether that is a fault is left to the
person who knows the board.

[`CKicadSchemPinoutCheck`] compares each symbol's pins with its part's datasheet: a symbol whose pins are numbered wrong
is wired wrong on the PCB, though the circuit converted from it works.  The pinouts are a table read from the datasheets
in `HCP65/Datasheets`
([Datasheets](../libraries/microprocessorlib/logic.md#datasheets)), found by the symbol's value.  A symbol whose pins differ is a
fault, Wrong pinout, told once for each part number a schematic has.  Bars and subscripts don't count, unless the part
has a pin with a bar and one without; one supply's name is as good as another's, and so is a ground's.  A pin that its
datasheet only numbers, as a D-sub's does, may be called anything.

Faults that show only as a circuit runs are found by its tests ([Testing a circuit](#testing-a-circuit)).  Every test of
the files checked is run with a signal watch on it
([Signal watch](../libraries/microprocessorlib/logic.md#signal-watch)), which leaves out the test's drivers and what
floats on the circuit's own pins.  [`CCircuitSignalFaults`] collects what it found, two chips' as one fault however many
of their pins and tests have it, and [`AddKicadSchemSignalFaults`] adds them to the faults of the schematics.  What a
machine's test finds is a fault of the board it is on, wherever in the machine that is.  A circuit drawn in LogiCim has
no schematic, so what its tests find isn't listed.

| Fault | Is |
|---|---|
| Outputs fight | two outputs that drive a net to different levels for 1ns or more |
| Control floats | a clock, enable or reset that is let go of and nothing pulls |
| Input floats | an input that nothing drives as its chip takes it in |
| Setup too short | an input that changes too soon before its chip takes it in, or an address during a write |
| Hold too short | an input that changes too soon after its chip takes it in |
| Pulse too short | a clock, enable or reset that is high or low for less than its chip needs |
| Not reset | a flip-flop, or what reaches a clock, enable or reset, that a reset leaves as it powered up |

Each says the test and row it is longest in, how long that is, or that it lasts until the next row, and any resistor
between the two.  A fight is unconfirmed if it rests on a time that isn't measured, as the W65C816S's letting go of its
data is.  A circuit with no tests has none of these.

The three after them say how long there was and how long the chip needs ([Setup, hold and pulse
widths](../libraries/microprocessorlib/logic.md#setup-hold-and-pulse-widths)).  What a test couldn't tell is listed
after the faults: a chip whose times aren't known, and inputs that only come too close in a row that drives several of
the circuit's at once.  A test that changes its data and its clock in rows of their own finds out.

The simulation only finds what happens in it, so the chips that no test has change an output are listed too, by board
([`CCircuitSignalFaults::GetChip`]).  Bus switches and resistors aren't among them, as what they pass on is another
chip's.  A board that no test has is not told of.

What isn't reset is found by running a test again, to the end of its first reset, from several random starting states
([`CCircuitPowerUps`]).  Each state is also run with all of its bits the other way round, so whatever isn't reset has
been both high and low.  A chip that remembers, whose outputs aren't then the same in every run, still has what it
powered up with.  Outputs that go on changing are left out, as those of a clock and what it runs.

A reset is a column with Reset in its name that the test drives active and then not.  A test with none isn't run again.

It's a fault if the chip is only flip-flops, or if a clock, an enable or a reset changes with it, straight or through
gates.  Other data, as a register of a byte, is listed apart: its first value matters only if something uses it before
it is written, which a check can't know.

A chip that isn't in the table is listed after the faults, not guessed at, and so is a maker's connector or switch
whose pins have names.

A fault keeps the uuid of its KiCad symbol, by which [`FindFaultPart`] finds the part in the project, or by its
reference if the project was converted before the symbol was drawn again.

A fault can be marked as recorded, with its number in a Faults file, or as not a fault, with why ([`SFaultMark`]).  Marked
ones are listed apart, so what is listed first is new.  The board's LogiCim file keeps its marks, as `#!text <FaultMark>`
elements after what it was converted from ([`CFaultMarks`]), so one on a shared sub-board holds in every project.  They
aren't part of its circuits: a marked board doesn't count as edited, and converting it again keeps them.

A mark is known by the kind of fault, the part's KiCad symbol and the pin.  It covers every place its board is at.  One
that is on no fault is listed too, as the fault was put right, or needs a board that wasn't checked
([`CKicadSchemFaults::SetMarks`]).  Converting a board again tells of those whose part, or connector's pin, has gone
([`GetMarksGone`]).

## Testing a circuit

A circuit's file can hold tests of what it is meant to do ([`SCircuitTest`]), as a programmer has for a 74 series chip.
A test is a table: a column for each pin or bus, and rows that say what to do to them and what they should then be.  A
column is a pin by its name, or a bus of pins that differ only in a number, `#!text A0..A15`, the lowest numbered the
least significant.  The pins of a circuit inside the tested one have the path to it before them, by the names of its
instances: `#!text Processor Board/B6/PID0..PID7`.

| Cell | The pins are |
|---|---|
| empty | driven as they were, or not, and not looked at |
| 0, 1, 3F | driven, a bus by its value in hex, from this row on |
| C | driven the other way and then back: a clock pulse |
| L, H, =3F, =3X | let go of, and should be low, high or that value; an X in it is a digit that can be anything |
| Z | let go of, and nothing should drive them; a pull may |
| X | let go of, and not looked at |

A column can also be a switch or a display, by its name.  A switch is worked and not driven: a 1 closes a contact, the
first contact the lowest bit, and an X puts it back as it is drawn.  A display is only read, as the segments that are
lit: A is the lowest bit, the dot the highest, and the first digit has the highest bits.  A display showing 1 is
`#!text =06`, its B and C.

[`CCircuitTestRun`] runs a test on a simulation of its circuit.  Its driver for each column is a chip of its own, as a
tester's socket is, which drives high at 3.3V or what the column says.  The table begins once the circuit has powered up
and settled.  If its first row has a time and drives nothing, it begins as the reset ends, with nothing settled, so a
program is watched from its first cycle.  A row sets its pins, then pulses its clocks, and then looks; each waits for the circuit to settle.  A
circuit with a clock of its own never does, so after 10µs the row fails and says it needs a time.  With a time a row is
looked at when that is up, and its clock has a third of it each way.  A pin is read by its voltage, as the pin on the
circuit shows it.

A test can also say that a part is otherwise than it is drawn ([`SCircuitTestPart`]), by the part's name after the path
to it: a memory holds another file, so one machine can run many programs, or a reset supervisor's reset is another time,
as a real one's 150ms is far longer than a program needs, or a switch debouncer waits another time.  The parts are changed as the run is made, in its simulation
alone, and only a view that knows how does it ([`CComponentView::ChangeForTest`]).  A reset that ends before the
machine's supplies are all up leaves its chips in states a real one's wouldn't.

A program is tested by what it leaves on pins: one test runs it for a row's time and then looks at a register's.

A run can stop after a row, with the circuit as it is then, and go on ([`CCircuitTestRun::RunTo`]).  It takes its drivers
off when it is killed.

The editor owns the run ([`CCircuitEditor::StartTest`]), as it does the simulation it is on, which is made afresh for it.
A change to the circuit or its tests ends the run, and so does another simulation.  A project saved meanwhile is saved
without its simulation, as a test's drivers aren't the circuit's.

A new test has a column for each of its circuit's pins, with those that make a bus in one
([`AddCircuitTestColumns`]).  A board's pin with no name but its connector's, as J1-15, has none: nothing says what it is.

[`CCircuitTestFiles`] runs every test of the files under a folder, each file in an editor of its own, and reports which
failed, which couldn't be run and which passed.

A file keeps its tests as `#!text <Test>` elements ([`CCircuitTests`]), written so they can be read and changed there: a row's
cells have spaces between and a `#!text .` for an empty one.  Its parts are `#!text <Part path="U1/IC46" contents="Test.bin"/>`
and `#!text <Part path="U1/IC2" resetTime="1000000"/>`, in nanoseconds as `#!text debounceTime` is.  The contents'
path is from the file's folder.  A BQ4802LY's `#!text resetTime` is how long it ignores writes for after its power is good.
The Tests tool window lists the parts a test can have so ([`GetCircuitTestParts`]) and edits them. As with its marks,
they don't count as editing a converted board, converting it again keeps them, and those with a pin or part that has
gone are told of ([`GetTestsGone`]). A circuit's tests follow it when it is renamed or moved to another file.

## Tests

| Test | Covers |
|---|---|
| [`TestLogicimLib/TestGateViews.cpp`], [`TestLogicimLib/TestTextViews.cpp`], [`TestLogicimLib/TestLogic74Views.cpp`] | views drawn, compared with reference images in Input |
| [`TestLogicimLib/TestCircuitFile.cpp`], [`TestLogicimLib/TestSimulationState.cpp`] | every view type round trip; a ring oscillator, one through an RC element, and a W65C816 saved mid-run run on identically once loaded; both processors' cores round trip; pulls on their own supply and on a rail |
| [`TestLogicimLib/TestMemoryView.cpp`], [`TestLogicimLib/TestChipBlockView.cpp`] | the memories, their contents' files and what is saved of them; a W65C816 with and without a layout, a clock's enable, a 74LVC1GX04 and an LTC6903; each peripheral's ports and an ATF16V8's program |
| [`TestLogicimLib/TestWiring.cpp`], [`TestLogicimLib/TestViewPaths.cpp`], [`TestLogicimLib/TestSubcircuits.cpp`] | nets, tunnels, splitters, paths and instances |
| [`TestLogicimLib/TestCircuitTests.cpp`] | a circuit's tests: a column's pins and a cell's text, rows that pass, fail, are timed or never settle, the pins and parts of circuits inside, what stops one from running, tests saved, loaded, undone, renamed and moved, a new test's columns, the editor's run and what ends it, a folder's tests and their report, switches worked and displays read, and what the tests find of the signals |
| [`TestLogicimLib/TestCircuitPowerUps.cpp`] | what a reset leaves as it powered up: a flip-flop, one that enables a chip through a gate, data, and what isn't told of; the row a reset ends in |
| [`TestLogicimLib/TestPlugs.cpp`] | a card plugged into one of a board's two sockets: signals both ways, undo, saved and loaded; what a plug can go to, why one doesn't fit, and a board renamed |
| [`TestLogicimLib/TestComponentSprites.cpp`], [`TestLogicimLib/TestCircuitGrid.cpp`] | the sprite cache and grid tiles draw as painting does |
| [`TestLogicimLib/TestTraceAutoConnector.cpp`], [`TestLogicimLib/TestCircuitEditor.cpp`] | routing (a blocked connection and its place, a port that is shut in, a port on another's port), and editing with undo |
| [`TestKicadImporterLib/TestKicadSchemLogicim.cpp`] | each converted schematic compared with its expected circuit in Input/Logicim; supply labels; boards on threads and cancelled; a board found by its library's Schematic field; a board's pins numbered by one connector, as a DIP's or by its symbol's Pinout field; each kind of fault an import keeps; memories with and without their files; a W65C816S, an LTC6903 and oscillators; the bus switches; the counters, shift register and FIFO; one schematic drawn as two sheets, its values from the sheets' fields, simulated through both |
| [`TestKicadImporterLib/TestKicadSchemBoardFiles.cpp`] | a file for each board: made, used again, its missing includes, changes in KiCad, converted again with undo, a folder converted again; the marks on faults kept, undone and told of when their part has gone; the part a fault is of; a machine read by its plugs; the importer's version |
| [`TestKicadImporterLib/TestKicadSchemFaults.cpp`] | small schematics written by the test: nets through boards, sheets and plugs, each fault of the supplies, inputs, outputs, levels and names, buses turned round and back, symbols with other pins than their datasheets, a fault told with its places, faults listed by their marks, a sheet's too, and faults of the signals at their pins |
| [`TestKicadImporterLib/TestKicadSchemPassives.cpp`] | every value form in HCP65/Kicad read; a test sheet's resistors, networks and RCs joined or made RC elements; the Clock Doubler's pulse at each edge, the PS2 Timing's packet pulse held through a burst and let go along R3 x C3; the Address Buffer 16bit's pulls, a line let go curving up over 10k x 13pF |
| [`TestKicadImporterLib/TestKicadSchemSwitches.cpp`] | each of the switches, the debouncer, the low side switch and the displays imported, pressed and lit; a switching regulator and a transistor held on, and one of each that isn't |
| [`TestKicadImporterLib/TestKicadSchemPower.cpp`] | Power and Reset and the Processor Reset Device imported and powered up: rails, regulators, the DS1813, the reset through R1 and its software reset; a small sheet's 74LVC4245 between 5V and 3.3V, with a part numbered from 1 and one with a power unit |
| [`TestKicadImporterLib/TestKicadSchemDecode.cpp`] | the decode of a small board (a series resistor, a pull up, a GND label) and of the HCP65 MPU Address Decode board |

The reference images of the first views were checked against Java Logicim's own renders when they were made
(2026-10-24): positions match, text sits about a pixel lower and a few hinted widths differ.

## Not done

- The circuit canvas is drawn whole every paint: drawing less needs change tracking in LogicimLib
  ([Drawing and Speed](../libraries/windowlib/drawing.md#not-done)).
- Placeholder circuits have no logic until it's drawn.
- A sheet's pin for a bus isn't joined, and nor is a global label to the same label on another sheet, or a connector in
  a sheet to the board's symbol.  A sheet's supply is its label's voltage, whatever it is wired to outside.  None of
  HCP65/Kicad/Computer's sheets has any of these (2026-12-23).
- An imported wire between pins in one column (the resets of chips stacked one above the other) steps sideways on its way
  down: HCP65 Device Reset's `#!text ~{Reset}` does twice between each two of its 74LVC273s.  The bend the router is hinted is a
  fraction of the way across from one pin to the other.  Pins in one column have no way across, so
  [`CKicadSchemSubnetGraph::GetBendFraction`] gives a half, which the router takes as the middle of the chips, and the
  wire steps towards it wherever it can.  With no hint for such a connection the wire is one straight line and the
  board still wires completely (tried on that board only, 2026-12-23); every schematic is to be laid out again after
  the change.
- An imported wire doesn't follow KiCad's: only its first bend is kept, as a hint.  Following KiCad's own path, and
  routing only where it's blocked, would also put the wire above where KiCad has it, away from the chips.
