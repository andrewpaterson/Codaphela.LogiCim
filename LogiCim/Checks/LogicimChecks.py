#!/usr/bin/env python3
#LogiCim's checks: LogiCim is run with LOGICIM_CHECK set to steps (see CLogicimApp::Check), which it runs once its
#window is set up, without showing it, and what it prints is checked.
#
#  LogicimChecks.py [logicim executable] [check name...]
#
#The executable defaults to ../../../build/LogiCimRelease/LogiCim.  Exits non-zero if a check fails.
import os, re, shutil, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
LOGICIM_DIR = os.path.join(HERE, '..', 'LogiCim')
ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))

#Each check: its name, its LOGICIM_CHECK steps, the lines (regular expressions) its output must have, in order, and
#lines it mustn't have.
CHECKS = [
	('commands', 'commands',
		[r'^Commands: [1-9][0-9]*$',	#ELogicimAction's actions, the commands only keys run, and a Place command for each library component no action places.
		 r'^Command: File\.LoadProject$',
		 r'^Command: Edit\.FlipHorizontally \[Control\+Shift\+F, H\] bound$',
		 r'^Command: Edit\.FlipVertically \[Control\+Shift\+F, V\] bound$',
		 r'^Command: File\.Exit$',
		 r'^Command: Edit\.StepUndo \[Control\+Alt\+Z\] bound$',
		 r'^Command: Edit\.StepRedo \[Control\+Alt\+Shift\+Z\] bound$',
		 r'^Command: Circuit\.LeaveSubcircuit \[Alt\+Backspace\] bound$',
		 r'^Command: File\.Settings \[Control\+Alt\+S\] bound$'],
		[r'NOT BOUND']),
	('menus-and-buttons', 'menus,buttons',
		[r'^Menu File: New Project \[File\.NewProject\] Load Project \[File\.LoadProject\] Save Project \[File\.SaveProject\] Recent Projects \[none\] Clear Recent Projects \[File\.ClearRecentProjects\] Import KiCad Schematic\.\.\. \[File\.ImportKicadSchematic\] Convert Again from KiCad \[File\.ConvertAgain\] Convert Folder Again from KiCad\.\.\. \[File\.ConvertFolderAgain\] Settings\.\.\. \[File\.Settings\] Exit \[File\.Exit\]$',
		 r'^Menu Edit: Undo \[Edit\.Undo\] Redo \[Edit\.Redo\] ',
		 r'^Menu View: .* Subcircuits \[View\.Subcircuits\] Simulation Tree \[View\.SimulationTree\] Faults \[View\.Faults\] Tests \[View\.Tests\] Back \[View\.Back\] Forward \[View\.Forward\] Go To\.\.\. \[View\.GoTo\]$',
		 r'^Menu Simulation: ',
		 r'^Menu Place: ',
		 r'^Menu Check: Check for Faults \[Check\.Faults\] Check Folder for Faults\.\.\. \[Check\.FolderFaults\] Mark Fault as Recorded\.\.\. \[Check\.MarkRecorded\] Mark as Not a Fault\.\.\. \[Check\.MarkNotAFault\] Remove Fault.s Mark \[Check\.RemoveMark\]$',
		 r'^Menu Test: New Test\.\.\. \[Test\.New\] Rename Test\.\.\. \[Test\.Rename\] Remove Test \[Test\.Remove\] Run Test \[Test\.Run\] Run Next Row \[Test\.RunRow\] Run to Row \[Test\.RunToRow\] Stop Test \[Test\.Stop\] Add Row \[Test\.AddRow\] Remove Row \[Test\.RemoveRow\] Add Column\.\.\. \[Test\.AddColumn\] Change Column\.\.\. \[Test\.ChangeColumn\] Remove Column \[Test\.RemoveColumn\] Browse\.\.\. \[Test\.BrowsePart\] Run Folder.s Tests\.\.\. \[Test\.RunFolder\]$',
		 r'^Menu Window: New Tab \[Window\.NewTab\] Reset Window Layout \[Window\.ResetLayout\]$',
		 r'^Buttons: [1-9][0-9]* with a command, 0 without$'],
		[r'(?<!Recent Projects )\[none\]']),	#Recent Projects opens its submenu; every other item runs a command.
	('run-commands', 'zoom,command:View.ZoomIn,zoom,command:View.ZoomOut,command:View.ZoomOut,zoom,command:View.ResetZoom,zoom',
		[r'^Zoom: 1\.00$', r'^Command View\.ZoomIn: run$', r'^Zoom: 2\.00$', r'^Command View\.ZoomOut: run$',
		 r'^Command View\.ZoomOut: run$', r'^Zoom: (0\.\d\d|1\.00)$', r'^Command View\.ResetZoom: run$', r'^Zoom: 1\.00$'],
		[r'Unknown check step', r'not run']),
	#A place is the circuit simulated and the path of instances into it (each instance's index and name in the circuit
	#before it); showing one simulates its circuit if it isn't, and enters the path; a place that's gone changes nothing.
	#Moving isn't a change to undo: undo shows where its change (here the load) was made, and waits for a second press.  Checks/Nested.xml: Main holds Boards U1 and U2 (0 and 1), each Board a pin (0) and Gate U3 (1).
	('places', ','.join(['load:../Checks/Nested.xml', 'place', 'showplace:Main:1', 'place', 'showplace:Main:1/1', 'place', 'showplace:Main:1/0',
						 'showplace:Main:2', 'showplace:Main:x', 'showplace:Gone:', 'place', 'showplace:Board:1', 'place', 'command:Edit.StepUndo', 'place', 'message',
						 'showplace:Main:', 'place']),
		[r'^Place: Main \(Main\)$', r'^Show place Main:1: shown$', r'^Place: Main 1:U2 \(Board\)$', r'^Show place Main:1/1: shown$',
		 r'^Place: Main 1:U2/1:U3 \(Gate\)$', r'^Show place Main:1/0: gone$', r'^Show place Main:2: gone$', r'^Show place Main:x: gone$',
		 r'^Show place Gone:: gone$', r'^Place: Main 1:U2/1:U3 \(Gate\)$', r'^Show place Board:1: shown$', r'^Place: Board 1:U3 \(Gate\)$',
		 r'^Place: Main \(Main\)$', r'^Message: Ctrl\+Alt\+Z again to undo the change in Main\.$', r'^Show place Main:: shown$', r'^Place: Main \(Main\)$'],
		[r'Unknown check step', r'ERROR']),
	#The Simulation pane: the circuit simulated and its instances, nested, the place edited selected with its parents
	#opened; a double click on a node edits its instance there.
	('simulation-tree', ','.join(['simtree', 'load:../Checks/Nested.xml', 'simtree', 'simactivate:1/1', 'place', 'simtree', 'showplace:Board:', 'simtree',
								  'command:View.SimulationTree']),
		[r'^Simulation tree: 1$', r'^Simulation node: \+Main \*$', r'^Simulation tree: 5$', r'^Simulation node: \+Main \*$', r'^Simulation node:   U1 \(Board\)$',
		 r'^Simulation node:     U3 \(Gate\)$', r'^Simulation node:   U2 \(Board\)$', r'^Simulation node:     U3 \(Gate\)$',
		 r'^Simulation node 1/1: activated$', r'^Place: Main 1:U2/1:U3 \(Gate\)$', r'^Simulation node: \+Main$', r'^Simulation node:   \+U2 \(Board\)$',
		 r'^Simulation node:     U3 \(Gate\) \*$', r'^Simulation tree: 2$', r'^Simulation node: \+Board \*$', r'^Simulation node:   U3 \(Gate\)$',
		 r'^Command View\.SimulationTree: run$'],
		[r'Unknown check step', r'ERROR', r"isn't done yet"]),
	#The Subcircuits pane: the circuits nothing uses (Main, Spare) at the top, under each the circuits it uses; a click
	#edits a circuit at its top, and the circuit edited is selected wherever it's edited from.
	('subcircuit-tree', ','.join(['subcircuits', 'load:../Checks/Nested.xml', 'subcircuits', 'subselect:2', 'place', 'subcircuits', 'subselect:3', 'place', 'subcircuits',
								  'showplace:Main:0/1', 'subcircuits']),
		[r'^Subcircuits tree: 1$', r'^Subcircuits node: Main \*$', r'^Subcircuits tree: 4$', r'^Subcircuits node: \+Main \*$', r'^Subcircuits node:   Board$',
		 r'^Subcircuits node:     Gate$', r'^Subcircuits node: Spare$', r'^Subcircuits node 2: selected$', r'^Place: Gate \(Gate\)$',
		 r'^Subcircuits node:   \+Board$', r'^Subcircuits node:     Gate \*$', r'^Subcircuits node 3: selected$', r'^Place: Spare \(Spare\)$',
		 r'^Subcircuits node: Spare \*$', r'^Subcircuits node:     Gate \*$'],
		[r'Unknown check step', r'ERROR']),
	#Back and Forward: each move (entering through the trees or the canvas, choosing a circuit) records the place it
	#left; Back goes to the latest, Forward back again; a new move forgets Forward's places, and a new project all of
	#them.
	('back-forward', ','.join(['load:../Checks/Nested.xml', 'history', 'command:View.Back', 'showplace:Main:0', 'simactivate:0/1', 'showplace:Board:', 'history',
							   'command:View.Back', 'place', 'command:View.Back', 'place', 'history', 'command:View.Forward', 'place', 'history',
							   'showplace:Main:1', 'history', 'command:View.Forward', 'new', 'history', 'commands']),
		[r'^History: back \[\] forward \[\]$', r'^Command View\.Back: not run$', r'^History: back \[Main 0:U1/1:U3, Main 0:U1, Main\] forward \[\]$',
		 r'^Command View\.Back: run$', r'^Place: Main 0:U1/1:U3 \(Gate\)$', r'^Place: Main 0:U1 \(Board\)$',
		 r'^History: back \[Main\] forward \[Main 0:U1/1:U3, Board\]$', r'^Command View\.Forward: run$', r'^Place: Main 0:U1/1:U3 \(Gate\)$',
		 r'^History: back \[Main 0:U1, Main\] forward \[Board\]$', r'^History: back \[Main 0:U1/1:U3, Main 0:U1, Main\] forward \[\]$',
		 r'^Command View\.Forward: not run$', r'^History: back \[\] forward \[\]$',
		 r'^Command: View\.Back \[Control\+Alt\+Cursor Left\] bound$', r'^Command: View\.Forward \[Control\+Alt\+Cursor Right\] bound$'],
		[r'Unknown check step', r'ERROR']),
	#Go To: every component in the circuit simulated and its instances, by name or by what it is (a 74 series part's
	#number, a subcircuit's circuit), with where it is; nets (tunnels and labels) by name; circuits by name.  Going to a
	#component enters the instance it's in and selects it, a step for Back.
	('go-to', ','.join(['load:../Checks/Nested.xml', 'goto:0:u12', 'goto:0:and', 'goto:0:board', 'goto:1:', 'goto:2:g', 'gotopick:0:u12:1', 'place',
						'history', 'gotopick:2:spare:0', 'place', 'goto:0:74lvc00', 'gotopick:0:zzz:0', 'commands']),
		[r'^Go to 0 \[u12\]: 2$', r'^Go to result: U12 AND Gate \[Main > U1 > U3\]$', r'^Go to result: U12 AND Gate \[Main > U2 > U3\]$',
		 r'^Go to 0 \[and\]: 2$', r'^Go to 0 \[board\]: 2$', r'^Go to result: U1 Board \[Main\]$', r'^Go to 1 \[\]: 3$', r'^Go to result: CLK \[Main\]$',
		 r'^Go to result: DATA \[Main > U1\]$', r'^Go to 2 \[g\]: 1$', r'^Go to result: Gate \[\]$', r'^Go to 0 \[u12\] 1: gone to$',
		 r'^Place: Main 1:U2/1:U3 \(Gate\)$', r'^History: back \[Main\] forward \[\]$', r'^Go to 2 \[spare\] 0: gone to$', r'^Place: Spare \(Spare\)$',
		 r'^Go to 0 \[74lvc00\]: 1$', r'^Go to result: IC8 74LVC00 \[Spare\]$', r'^Go to 0 \[zzz\] 0: none$', r'^Command: View\.GoTo \[Control\+N\] bound$'],
		[r'Unknown check step', r'ERROR']),
	#A tab that isn't edited follows the project: an instance before its own going moves its path's index (it's found
	#by name), and undo moves it back; the instance it's inside going trims it to what's left; its circuit going
	#(undone back past the load) closes it.
	('tab-places', ','.join(['load:../Checks/Nested.xml', 'newtab:Main:1/1', 'newtab:Main:1', 'activatetab:0', 'gotopick:0:u1 board:0',
							 'command:Edit.Delete', 'tabs', 'command:Edit.Undo', 'tabs', 'activatetab:2', 'gotopick:0:u3 gate:1', 'command:Edit.Delete',
							 'activatetab:0', 'tabs']),
		[r'^Command Edit\.Delete: run$', r'^Tab 1: Gate in U3 \[Main 0:U2/1:U3\]$', r'^Tab 2: Board in U2 \[Main 0:U2\]$',
		 r'^Command Edit\.Undo: run$', r'^Tab 1: Gate in U3 \[Main 1:U2/1:U3\]$', r'^Tab 2: Board in U2 \[Main 1:U2\]$',
		 r'^Command Edit\.Delete: run$', r'^Tab 1: Board in U2 \[Main 1:U2\]$', r'^Tab 2: Board in U2 \[Main 1:U2\]$'],
		[r'Unknown check step', r'ERROR']),
	('tab-circuit-gone', ','.join(['new', 'load:../Checks/Nested.xml', 'newtab:Spare:', 'newtab:Main:1', 'activatetab:0', 'tabs',
								   'command:Edit.Undo', 'command:Edit.Undo', 'command:Edit.Undo', 'place', 'tabs']),
		[r'^Tabs: 3$', r'^Tab 1: Spare \[Spare\]$', r'^Place: Main \(Main\)$', r'^Tabs: 2$', r'^Tab 0: Main \[Main\] \*$', r'^Tab 1: Main \[Main\]$'],
		[r'Unknown check step', r'ERROR']),
	#New Subcircuit is a change: the project is changed, undo takes the subcircuit away and redo brings it back.  A name
	#that's taken, or none, is refused.
	('new-subcircuit', ','.join(['new', 'newsubcircuit:Spare', 'modified', 'subcircuits', 'place', 'command:Edit.Undo', 'subcircuits', 'place',
								 'command:Edit.Redo', 'subcircuits', 'newsubcircuit:Spare', 'newsubcircuit:']),
		[r'^New subcircuit Spare: made$', r'^Modified: yes$', r'^Subcircuits tree: 2$', r'^Place: Spare \(Spare\)$', r'^Command Edit\.Undo: run$',
		 r'^Subcircuits tree: 1$', r'^Place: Main \(Main\)$', r'^Command Edit\.Redo: run$', r'^Subcircuits tree: 2$',
		 r'^New subcircuit Spare: There is already a subcircuit called Spare\.$', r'^New subcircuit : A subcircuit needs a name\.$'],
		[r'Unknown check step', r'ERROR']),
	#Undo never undoes what can't be seen: a change made where the editor isn't is shown by the first press, which says
	#so, and undone by the second; one made where it is is undone at once.  Redo too.
	('undo-out-of-view', ','.join(['load:../Checks/Nested.xml', 'gotopick:0:u12 and:0', 'command:Edit.Delete', 'showplace:Main:', 'command:Edit.Undo',
								   'place', 'message', 'goto:0:u12', 'command:Edit.Undo', 'place', 'message', 'goto:0:u12', 'showplace:Main:',
								   'command:Edit.Redo', 'place', 'message', 'command:Edit.Redo', 'goto:0:u12', 'command:Edit.Undo', 'place', 'message']),
		[r'^Command Edit\.Delete: run$', r'^Command Edit\.Undo: run$', r'^Place: Main 0:U1/1:U3 \(Gate\)$',
		 r'^Message: Ctrl\+Z again to undo the change in Gate in U3\.$', r'^Go to 0 \[u12\]: 0$', r'^Command Edit\.Undo: run$',
		 r'^Place: Main 0:U1/1:U3 \(Gate\)$', r'^Message: $', r'^Go to 0 \[u12\]: 2$', r'^Command Edit\.Redo: run$', r'^Place: Main 0:U1/1:U3 \(Gate\)$',
		 r'^Message: Ctrl\+Shift\+Z again to redo the change in Gate in U3\.$', r'^Command Edit\.Redo: run$', r'^Go to 0 \[u12\]: 0$',
		 r'^Command Edit\.Undo: run$', r'^Place: Main 0:U1/1:U3 \(Gate\)$', r'^Message: $'],
		[r'Unknown check step', r'ERROR']),
	#Over the circuit bare and shifted letters are its keys (Logicim's KeyInputsFactory's), and the Global ones still work.
	('circuit-keys', 'commands,keys:Circuit:R,keys:Circuit:Shift+R,keys:Circuit:Shift+A,keys:Circuit:P,keys:Circuit:M,keys:Circuit:Control+Alt+S,keys:Global:R,command:Place.AndGate',
		[r'^Command: Edit\.RotateLeft \[R \(Circuit\)\] bound$',
		 r'^Command: Edit\.FlipHorizontally \[Control\+Shift\+F, H\] bound$',
		 r'^Command: Place\.Power \[V \(Circuit\)\] bound$',
		 r'^Command: Edit\.Move \[M \(Circuit\)\] bound$',
		 r'^Command: Place\.AndGate \[Shift\+A \(Circuit\)\] bound$',
		 r'^Command: Place\.Logic74Package:00$',
		 r'^Keys R in Circuit: Edit\.RotateLeft$', r'^Keys Shift\+R in Circuit: Edit\.RotateRight$',
		 r'^Keys Shift\+A in Circuit: Place\.AndGate$', r'^Keys P in Circuit: Place\.Pin$', r'^Keys M in Circuit: Edit\.Move$',
		 r'^Keys Control\+Alt\+S in Circuit: File\.Settings$', r'^Keys R in Global: none$',
		 r'^Command Place\.AndGate: run$'],
		[r'Unknown check step', r'NOT BOUND', r'not run']),
]


def Run(szExecutable, szSteps, asExtraEnv=None):
	asEnv = dict(os.environ)
	asEnv.pop('LOGICIM_SETTINGS', None)
	asEnv.pop('LOGICIM_RECENT', None)
	asEnv.pop('LOGICIM_LAYOUT', None)
	asEnv.pop('LOGICIM_KEYMAP', None)
	asEnv.pop('LOGICIM_KEYMAP_EDITS', None)
	asEnv.pop('LOGICIM_CHOOSER_EDITS', None)
	asEnv['LOGICIM_CHECK'] = szSteps
	if asExtraEnv:
		asEnv.update(asExtraEnv)
	cResult = subprocess.run([szExecutable], cwd=LOGICIM_DIR, env=asEnv, capture_output=True, timeout=120)
	szOut = cResult.stdout.decode('latin-1') + cResult.stderr.decode('latin-1')
	#On Windows the lines end CR LF (twice CR from text mode): the patterns end at $.
	return cResult.returncode, szOut.replace('\r', '').split('\n')


def Check(szExecutable, szName, szSteps, aszExpected, aszForbidden, asExtraEnv=None):
	iCode, aszLines = Run(szExecutable, szSteps, asExtraEnv)
	aszProblems = []
	if iCode != 0:
		aszProblems.append('exited with %d' % iCode)
	iLine = 0
	for szExpected in aszExpected:
		while (iLine < len(aszLines)) and not re.search(szExpected, aszLines[iLine]):
			iLine += 1
		if iLine == len(aszLines):
			aszProblems.append('no line (in order) matching: ' + szExpected)
			break
		iLine += 1
	#A dialog shown from input or a tick, rather than from a posted call, is logged by CWindow::ShowModal: every check
	#fails on one.
	aszForbidden = aszForbidden + [r'was shown from input to \[', r'was shown from a tick of \[']
	if os.environ.get('LOGICIM_VERIFY_REDRAW'):
		#Every partial paint is checked against drawing all of the window; one that differed is logged.
		aszForbidden = aszForbidden + [r'A partial paint of']
	for szForbidden in aszForbidden:
		for szLine in aszLines:
			if re.search(szForbidden, szLine):
				aszProblems.append('forbidden line: ' + szLine)
	if aszProblems:
		print('FAIL ' + szName)
		for szProblem in aszProblems:
			print('    ' + szProblem)
		print('    output:')
		for szLine in aszLines:
			print('    | ' + szLine)
		return False
	print('pass ' + szName)
	return True


#Import KiCad Schematic and Load Project each open where they were last used, kept apart and kept between runs in
#LOGICIM_SETTINGS; Save Project offers the project's own file.  A scripted run without LOGICIM_SETTINGS keeps nothing.
def CheckRememberedFiles(szExecutable):
	szDirectory = tempfile.mkdtemp(prefix='LogicimChecks')
	try:
		szSettings = os.path.join(szDirectory, 'Settings.xml')
		szProjects = os.path.join(szDirectory, 'Projects')
		szKicad = os.path.join(szDirectory, 'Kicad')
		os.makedirs(szProjects)
		os.makedirs(szKicad)
		szProject = os.path.join(szProjects, 'FlipFlop.xml')
		shutil.copy(os.path.join(LOGICIM_DIR, 'FlipFlop.xml'), szProject)
		szSchematic = os.path.join(szKicad, 'Empty.kicad_sch')
		with open(szSchematic, 'w') as cFile:
			cFile.write('(kicad_sch (version 20250114) (generator "eeschema") (uuid "root") (paper "A4"))\n')
		szImported = os.path.join(szDirectory, 'LogiCim', 'Empty.xml')
		szSaved = os.path.join(szProjects, 'Saved.xml')
		szMissing = os.path.join(szProjects, 'Missing.xml')
		asEnv = {'LOGICIM_SETTINGS': szSettings}
		E = re.escape

		bPassed = Check(szExecutable, 'remembered-files', ','.join(['files', 'load:' + szProject, 'files', 'import:' + szSchematic, 'files', 'save:' + szSaved, 'files', 'load:' + szMissing, 'files']),
			[r'^Project file: \[\]$', r'^Load Project opens: \[Project\.xml\]$', r'^Import KiCad Schematic opens: \[Schematic\.kicad_sch\]$',
			 r'loaded$',
			 r'^Project file: \[%s\]$' % E(szProject), r'^Load Project opens: \[%s\]$' % E(szProject), r'^Save Project opens: \[%s\]$' % E(szProject),
			 r'imported$',
			 r'^Project file: \[%s\]$' % E(szImported), r'^Load Project opens: \[%s\]$' % E(szProject), r'^Save Project opens: \[%s\]$' % E(szImported), r'^Import KiCad Schematic opens: \[%s\]$' % E(szSchematic),
			 r'saved$',
			 r'^Project file: \[%s\]$' % E(szSaved), r'^Load Project opens: \[%s\]$' % E(szProject),
			 r'not loaded$',
			 r'^Project file: \[%s\]$' % E(szSaved), r'^Load Project opens: \[%s\]$' % E(szProject)],
			[r'Unknown check step'], asEnv)
		bPassed = Check(szExecutable, 'remembered-files-read', 'files',
			[r'^Project file: \[\]$', r'^Load Project opens: \[%s\]$' % E(szProject), r'^Import KiCad Schematic opens: \[%s\]$' % E(szSchematic)],
			[], asEnv) and bPassed
		os.remove(szSettings)
		bPassed = Check(szExecutable, 'remembered-files-scripted', 'load:' + szProject + ',files',
			[r'loaded$', r'^Load Project opens: \[%s\]$' % E(szProject)],
			[], {'HOME': szDirectory, 'APPDATA': szDirectory}) and bPassed
		if os.path.exists(szSettings) or os.path.exists(os.path.join(szDirectory, '.config')) or os.path.exists(os.path.join(szDirectory, 'LogiCim')):
			print('FAIL remembered-files-scripted\n    a settings file was written')
			bPassed = False
		return bPassed
	finally:
		shutil.rmtree(szDirectory, ignore_errors=True)


#An import cancelled (its dialog's Cancel) leaves the project, its file and where Import KiCad Schematic opens as they
#were; the same schematic imports afterwards.
def CheckCancelledImport(szExecutable):
	szDirectory = tempfile.mkdtemp(prefix='LogicimChecks')
	try:
		szProject = os.path.join(szDirectory, 'FlipFlop.xml')
		shutil.copy(os.path.join(LOGICIM_DIR, 'FlipFlop.xml'), szProject)
		szSchematic = os.path.join(szDirectory, 'Empty.kicad_sch')
		with open(szSchematic, 'w') as cFile:
			cFile.write('(kicad_sch (version 20250114) (generator "eeschema") (uuid "root") (paper "A4"))\n')
		E = re.escape

		return Check(szExecutable, 'cancelled-import', ','.join(['load:' + szProject, 'cancelimport:' + szSchematic, 'files', 'modified', 'import:' + szSchematic, 'files']),
			[r'loaded$',
			 r'^Cancelled import %s: not imported$' % E(szSchematic),
			 r'^Project file: \[%s\]$' % E(szProject), r'^Import KiCad Schematic opens: \[Schematic\.kicad_sch\]$', r'^Modified: no$',
			 r'^Import %s: imported$' % E(szSchematic),
			 r'^Project file: \[\]$', r'^Import KiCad Schematic opens: \[%s\]$' % E(szSchematic)],
			[r'Unknown check step'], {'LOGICIM_SETTINGS': os.path.join(szDirectory, 'Settings.xml')})
	finally:
		shutil.rmtree(szDirectory, ignore_errors=True)


#Each board of an import goes in a file of its own, written when the project is saved: under LogiCim as its schematic is
#under Kicad.  Importing the board again opens its file, which says when the schematic has changed.  Convert Again converts
#the board shown, and undo takes it back; Convert Folder Again writes them all but those changed in LogiCim.
def CheckBoardFiles(szExecutable):
	szDirectory = tempfile.mkdtemp(prefix='LogicimChecks')
	try:
		szInput = os.path.join(LOGICIM_DIR, '..', '..', 'Tests', 'TestKicadImporterLib', 'TestKicadImporterLib', 'Input')
		szReset = os.path.join(szDirectory, 'Kicad', 'Reset', 'Power and Reset.kicad_sch')
		szMain = os.path.join(szDirectory, 'Kicad', 'Main', 'Main.kicad_sch')
		os.makedirs(os.path.dirname(szReset))
		os.makedirs(os.path.dirname(szMain))
		shutil.copy(os.path.join(szInput, 'Power and Reset.kicad_sch'), szReset)
		szText = open(os.path.join(szInput, 'Kicad', 'Library', 'Two Headers', 'Two Headers.kicad_sch')).read()
		with open(szMain, 'w') as cFile:
			cFile.write(szText.replace('${_658_COMPUTER_}/', '../Reset/'))
		szMainFile = os.path.join(szDirectory, 'LogiCim', 'Main', 'Main.xml')
		szResetFile = os.path.join(szDirectory, 'LogiCim', 'Reset', 'Power and Reset.xml')
		asEnv = {'LOGICIM_SETTINGS': os.path.join(szDirectory, 'Settings.xml'), 'LOGICIM_RECENT': os.path.join(szDirectory, 'RecentProjects.xml')}
		E = re.escape
		bPassed = Check(szExecutable, 'board-files', ','.join(['import:' + szMain, 'files', 'modified', 'subcircuits', 'save:' + szMainFile, 'title', 'new', 'import:' + szMain, 'files', 'modified']),
			[r'^Import %s: imported$' % E(szMain), r'^Project file: \[%s\]$' % E(szMainFile), r'^Modified: no$', r'^Subcircuits node:   Power and Reset$', r'^Save .*: saved$',
			 r'^Title: Main\.xml - LogiCim$', r'^New project: made$', r'^Import %s: imported$' % E(szMain), r'^Project file: \[%s\]$' % E(szMainFile), r'^Modified: no$'],
			[r'Unknown check step', r'ERROR', r'^KiCad changes', r'^Import faults'], asEnv)
		if not (os.path.exists(szMainFile) and os.path.exists(szResetFile)):
			print('FAIL board-files\n    a board has no file')
			return False
		szText = open(szReset).read()
		with open(szReset, 'w') as cFile:
			cFile.write(szText.replace('~{Reset}_{5V}', '~{Reset}_{5VA}'))
		szBefore = open(szResetFile).read()
		bPassed = Check(szExecutable, 'convert-again', ','.join(['load:' + szMainFile, 'showplace:Main:0', 'title', 'convertagain', 'modified', 'title', 'command:Edit.Undo', 'modified', 'command:Edit.Redo', 'modified',
																  'showplace:Main:', 'convertagain', 'save:' + szMainFile, 'modified', 'load:' + szMainFile]),
			[r'^KiCad changes:$', r'^Boards whose KiCad schematic has changed since they were converted: 1$', r'^    Power and Reset$', r'^Load .*: loaded$',
			 r'^Title: Power and Reset\.xml in Main\.xml - LogiCim$', r'^Convert again: converted$', r'^Modified: yes$', r'^Title: Power and Reset\.xml in Main\.xml - LogiCim$',
			 r'^Command Edit\.Undo: run$', r'^Modified: no$', r'^Command Edit\.Redo: run$', r'^Modified: yes$',
			 r'^Convert again: converted$', r'^Save .*: saved$', r'^Modified: no$', r'^Load .*: loaded$'],
			[r'Unknown check step', r'ERROR', r'^Load messages', r'^Import faults'], asEnv) and bPassed
		if '5VA' not in open(szResetFile).read():
			print('FAIL convert-again\n    the board converted again wasn\'t written')
			bPassed = False
		szEdited = os.path.join(szDirectory, 'LogiCim', 'Edited.xml')
		shutil.copy(os.path.join(szDirectory, 'Kicad', 'Reset', 'Power and Reset.kicad_sch'), os.path.join(szDirectory, 'Kicad', 'Edited.kicad_sch'))
		with open(szReset, 'w') as cFile:
			cFile.write(szText)
		szFolder = os.path.join(szDirectory, 'LogiCim')
		bPassed = Check(szExecutable, 'convert-folder', ','.join(['import:' + os.path.join(szDirectory, 'Kicad', 'Edited.kicad_sch'), 'newsubcircuit:Mine', 'save:' + szEdited, 'convertagain', 'load:' + szMainFile, 'convertfolder:' + szFolder, 'modified', 'files',
																   'convertfolder:' + os.path.join(szDirectory, 'Kicad')]),
			[r'^Import .*: imported$', r'^Save .*: saved$', r'^Load .*: loaded$', r'^Boards converted again: 2$', r'^Boards changed in LogiCim, left as they are: 1$', r'^    %s$' % E(szEdited),
			 r'^Convert folder %s: converted$' % E(szFolder), r'^Modified: no$', r'^Project file: \[%s\]$' % E(szMainFile), r'^Boards converted again: 0$', r'^Convert folder .*Kicad: none converted$'],
			[r'Unknown check step', r'ERROR', r'^Load messages'], asEnv) and bPassed
		if ('5VA' in open(szResetFile).read()) or ('Mine' not in open(szEdited).read()):
			print('FAIL convert-folder\n    the files aren\'t as the schematics are now')
			bPassed = False
		return bPassed
	finally:
		shutil.rmtree(szDirectory, ignore_errors=True)


#File, Recent Projects: the projects loaded or saved, the latest first, each once, kept between runs in LOGICIM_RECENT.
#One chosen is loaded; one that isn't there any more is taken off; Clear Recent Projects leaves none.
def CheckRecentProjects(szExecutable):
	szDirectory = tempfile.mkdtemp(prefix='LogicimChecks')
	try:
		szRecent = os.path.join(szDirectory, 'RecentProjects.xml')
		szProject = os.path.join(szDirectory, 'FlipFlop.xml')
		szGone = os.path.join(szDirectory, 'Gone.xml')
		szSaved = os.path.join(szDirectory, 'Saved.xml')
		shutil.copy(os.path.join(LOGICIM_DIR, 'FlipFlop.xml'), szProject)
		shutil.copy(os.path.join(LOGICIM_DIR, 'FlipFlop.xml'), szGone)
		asEnv = {'LOGICIM_RECENT': szRecent, 'LOGICIM_SETTINGS': os.path.join(szDirectory, 'Settings.xml')}
		E = re.escape

		bPassed = Check(szExecutable, 'recent-projects', ','.join(['recent', 'load:' + szGone, 'load:' + szProject, 'save:' + szSaved, 'load:' + szProject, 'recent']),
			[r'^Recent Projects: 1$', r'^Recent: \[\(No recent projects\)\] disabled$',
			 r'^Recent Projects: 3$', r'^Recent: \[1 %s\]$' % E(szProject), r'^Recent: \[2 %s\]$' % E(szSaved), r'^Recent: \[3 %s\]$' % E(szGone)],
			[r'Unknown check step'], asEnv)
		os.remove(szGone)
		bPassed = Check(szExecutable, 'recent-projects-read', 'recent,openrecent:3,recent,openrecent:2,files,recent,clearrecent,recent',
			[r'^Recent Projects: 3$', r'^Recent: \[3 %s\]$' % E(szGone),
			 r'^Open recent 3: not loaded$', r'^Recent Projects: 2$', r'^Recent: \[2 %s\]$' % E(szSaved),
			 r'^Open recent 2: loaded$', r'^Project file: \[%s\]$' % E(szSaved),
			 r'^Recent Projects: 2$', r'^Recent: \[1 %s\]$' % E(szSaved), r'^Recent: \[2 %s\]$' % E(szProject),
			 r'^Recent projects cleared$', r'^Recent Projects: 1$', r'^Recent: \[\(No recent projects\)\] disabled$'],
			[r'Unknown check step'], asEnv) and bPassed
		bPassed = Check(szExecutable, 'recent-projects-cleared', 'recent',
			[r'^Recent Projects: 1$', r'^Recent: \[\(No recent projects\)\] disabled$'],
			[], asEnv) and bPassed
		return bPassed
	finally:
		shutil.rmtree(szDirectory, ignore_errors=True)


#File, New Project: the project loaded is closed and an empty "Main" circuit, without a file, edited in its place;
#Load Project still opens where it did and the recent projects stay.  Undo goes back to the old project.
def CheckNewProject(szExecutable):
	szDirectory = tempfile.mkdtemp(prefix='LogicimChecks')
	try:
		szProject = os.path.join(szDirectory, 'FlipFlop.xml')
		szEmpty = os.path.join(szDirectory, 'Empty.xml')
		szUndone = os.path.join(szDirectory, 'Undone.xml')
		shutil.copy(os.path.join(LOGICIM_DIR, 'FlipFlop.xml'), szProject)
		asEnv = {'LOGICIM_RECENT': os.path.join(szDirectory, 'RecentProjects.xml'), 'LOGICIM_SETTINGS': os.path.join(szDirectory, 'Settings.xml')}
		E = re.escape

		bPassed = Check(szExecutable, 'new-project', ','.join(['load:' + szProject, 'new', 'files', 'recent', 'save:' + szEmpty, 'command:Edit.Undo', 'save:' + szUndone]),
			[r'loaded$', r'^New project: made$',
			 r'^Project file: \[\]$', r'^Load Project opens: \[%s\]$' % E(szProject),
			 r'^Recent Projects: 1$', r'^Recent: \[1 %s\]$' % E(szProject),
			 r'saved$', r'^Command Edit\.Undo: run$', r'saved$'],
			[r'Unknown check step'], asEnv)
		aszProblems = []
		if os.path.exists(szEmpty):
			szText = open(szEmpty).read()
			if (re.findall(r'<Circuit ', szText) != ['<Circuit ']) or ('<Circuit type="Main"/>' not in szText):
				aszProblems.append('the new project is not one empty Main circuit:\n' + szText)
		else:
			aszProblems.append('the new project was not saved')
		if not os.path.exists(szUndone) or (open(szUndone).read().count('<Component') != open(szProject).read().count('<Component')):
			aszProblems.append('Undo did not go back to the project loaded')
		if aszProblems:
			print('FAIL new-project-saved')
			for szProblem in aszProblems:
				print('    ' + szProblem)
			return False
		print('pass new-project-saved')
		return bPassed
	finally:
		shutil.rmtree(szDirectory, ignore_errors=True)


#Whether the project has changes (which closing it asks to save) and its file follow undo and redo: an edit changes it,
#undoing back to where it was loaded or saved leaves it unchanged, and undoing back past a project's start (a load or
#New Project) goes back to the project before it with its file.
def CheckProjectChanges(szExecutable):
	szDirectory = tempfile.mkdtemp(prefix='LogicimChecks')
	try:
		szA = os.path.join(szDirectory, 'A.xml')
		szB = os.path.join(szDirectory, 'B.xml')
		szSaved = os.path.join(szDirectory, 'A2.xml')
		shutil.copy(os.path.join(LOGICIM_DIR, 'FlipFlop.xml'), szA)		#Loads with a component selected.
		shutil.copy(os.path.join(LOGICIM_DIR, 'FlipFlop.xml'), szB)
		asEnv = {'LOGICIM_RECENT': os.path.join(szDirectory, 'RecentProjects.xml'), 'LOGICIM_SETTINGS': os.path.join(szDirectory, 'Settings.xml')}
		E = re.escape

		bPassed = Check(szExecutable, 'project-changes', ','.join(['modified', 'load:' + szA, 'modified', 'command:Edit.Delete', 'modified',
			'command:Edit.Undo', 'modified', 'command:Edit.Redo', 'modified', 'save:' + szSaved, 'modified', 'command:Edit.Undo', 'modified',
			'command:Edit.Redo', 'modified', 'new', 'modified']),
			[r'^Modified: no$', r'loaded$', r'^Modified: no$', r'^Command Edit\.Delete: run$', r'^Modified: yes$',
			 r'^Command Edit\.Undo: run$', r'^Modified: no$', r'^Command Edit\.Redo: run$', r'^Modified: yes$',
			 r'saved$', r'^Modified: no$', r'^Command Edit\.Undo: run$', r'^Modified: yes$', r'^Command Edit\.Redo: run$', r'^Modified: no$',
			 r'^New project: made$', r'^Modified: no$'],
			[r'Unknown check step', r'not run'], asEnv)
		bPassed = Check(szExecutable, 'project-close', ','.join(['close', 'load:' + szA, 'close', 'command:Edit.Delete', 'close',
			'command:Edit.Undo', 'close']),
			[r'^Close: closes$', r'loaded$', r'^Close: closes$', r'^Command Edit\.Delete: run$', r'^Close: asks to save$',
			 r'^Command Edit\.Undo: run$', r'^Close: closes$'],
			[r'Unknown check step', r'not run'], asEnv) and bPassed
		bPassed = Check(szExecutable, 'project-undo-file', ','.join(['load:' + szA, 'save:' + szSaved, 'load:' + szB, 'files',
			'command:Edit.Undo', 'files', 'modified', 'command:Edit.Redo', 'files', 'new', 'files', 'command:Edit.Undo', 'files', 'command:Edit.Redo', 'files']),
			[r'^Project file: \[%s\]$' % E(szB),
			 r'^Command Edit\.Undo: run$', r'^Project file: \[%s\]$' % E(szSaved), r'^Save Project opens: \[%s\]$' % E(szSaved), r'^Modified: no$',
			 r'^Command Edit\.Redo: run$', r'^Project file: \[%s\]$' % E(szB),
			 r'^New project: made$', r'^Project file: \[\]$',
			 r'^Command Edit\.Undo: run$', r'^Project file: \[%s\]$' % E(szB),
			 r'^Command Edit\.Redo: run$', r'^Project file: \[\]$'],
			[r'Unknown check step', r'not run'], asEnv) and bPassed
		return bPassed
	finally:
		shutil.rmtree(szDirectory, ignore_errors=True)


#Check, Check for Faults lists the faults in the wiring of the project's schematics, read from KiCad as they are now, each
#under its schematic; clicking one goes to its part in the board it's on.  Check Folder for Faults writes a text file.
def CheckFaults(szExecutable):
	szDirectory = tempfile.mkdtemp(prefix='LogicimChecks')
	try:
		szInput = os.path.join(LOGICIM_DIR, '..', '..', 'Tests', 'TestKicadImporterLib', 'TestKicadImporterLib', 'Input')
		szReset = os.path.join(szDirectory, 'Kicad', 'Reset', 'Power and Reset.kicad_sch')
		szMain = os.path.join(szDirectory, 'Kicad', 'Main', 'Main.kicad_sch')
		os.makedirs(os.path.dirname(szReset))
		os.makedirs(os.path.dirname(szMain))
		szText = open(os.path.join(szInput, 'Power and Reset.kicad_sch')).read()
		with open(szReset, 'w') as cFile:
			cFile.write(open(os.path.join(szInput, 'Power and Reset.kicad_sch')).read().replace('448-376', 'No-Datasheet'))
		with open(szMain, 'w') as cFile:
			cFile.write(open(os.path.join(szInput, 'Kicad', 'Library', 'Two Headers', 'Two Headers.kicad_sch')).read().replace('${_658_COMPUTER_}/', '../Reset/'))
		szMainFile = os.path.join(szDirectory, 'LogiCim', 'Main', 'Main.xml')
		szFaults = os.path.join(szDirectory, 'Faults.txt')
		asEnv = {'LOGICIM_SETTINGS': os.path.join(szDirectory, 'Settings.xml'), 'LOGICIM_RECENT': os.path.join(szDirectory, 'RecentProjects.xml')}
		bPassed = Check(szExecutable, 'faults-none', ','.join(['faults', 'import:' + szReset, 'faults', 'import:' + szMain, 'save:' + szMainFile]),
			[r'^Faults tree: 1$', r'^Faults node: \+Not checked', r'^Import .*: imported$', r'^Faults tree: 3$', r'^Faults node: \+No faults', r'^Faults node: \+Parts whose pins', r'^Faults node:   \+No-Datasheet', r'^Import .*: imported$', r'^Save .*: saved$'],
			[r'Unknown check step', r'ERROR'], asEnv)
		#The two boards' resets are joined.  One of the labels that join the chips to the 3.3V regulator renamed: nothing supplies IC7.
		with open(szReset, 'w') as cFile:
			cFile.write(szText.replace('(label "3.3V"', '(label "Cut"', 1))
		bPassed = Check(szExecutable, 'faults', ','.join(['load:' + szMainFile, 'faults', 'faultselect:4', 'place', 'checkfolder:' + os.path.join(szDirectory, 'LogiCim') + ':' + szFaults,
														   'checkfolder:' + os.path.join(szDirectory, 'Kicad') + ':' + szFaults + '2']),
			[r'^Load .*: loaded$', r'^Faults node: \+Power and Reset$', r'^Faults node:   .*IC4 pin 4: its Y is joined to IC7 pin 4 of another Power and Reset, and both are always on \(on Main B2\)$', r'^Faults node:   .*IC7 pin 5: nothing supplies its 3V$', r'^Fault node 4: selected$', r'^Place: Main .*B1 \(Power and Reset\)$',
			 r'^Faults: 4, in 1 boards with the boards on them\.$', r'^Check folder .*LogiCim: written$', r'^No LogiCim file under the folder was converted from KiCad\.$', r'^Check folder .*Kicad: not written$'],
			[r'Unknown check step', r'ERROR'], asEnv) and bPassed
		#A mark is on the sub-board's fault, listed apart, undone and redone, and saved with the project in the sub-board's file.
		bPassed = Check(szExecutable, 'faults-marked', ','.join(['load:' + szMainFile, 'faults', 'faultselect:4', 'markfault:Recorded:12', 'faulttree', 'command:Edit.Undo', 'message', 'faulttree', 'command:Edit.Redo', 'save:' + szMainFile,
																  'checkfolder:' + os.path.join(szDirectory, 'LogiCim') + ':' + szFaults]),
			[r'^Fault node 4: selected$', r'^Mark fault Recorded:12: marked$', r'^Faults node: \+Recorded$', r'^Faults node:   \+Power and Reset$', r'^Faults node:     .*\(Recorded: 12\)$', r'^Faults node: \+Power and Reset$',
			 r'^Save .*: saved$', r'^Faults: 3, in 1 boards'],
			[r'Unknown check step', r'ERROR'], asEnv) and bPassed
		if '(Recorded: 12)' not in open(szFaults).read():
			print('FAIL faults-marked\n    the text file doesn\'t have the mark')
			bPassed = False
		if not os.path.exists(szFaults) or ('No supply, IC7 pin 5' not in open(szFaults).read()):
			print('FAIL faults\n    the text file doesn\'t have the fault')
			bPassed = False

		#Checks/Fight.kicad_sch: two buffers' outputs on one net, which fight in the test's second row.  The tests are run as they were saved.
		szFight = os.path.join(szDirectory, 'Kicad', 'Fight', 'Fight.kicad_sch')
		szFightFile = os.path.join(szDirectory, 'LogiCim', 'Fight', 'Fight.xml')
		os.makedirs(os.path.dirname(szFight))
		shutil.copy(os.path.join(LOGICIM_DIR, '..', 'Checks', 'Fight.kicad_sch'), szFight)
		bPassed = Check(szExecutable, 'faults-fight', ','.join(['import:' + szFight, 'newtest:Both', 'testcell:0:1:1', 'testcell:0:2:3', 'command:Test.AddRow', 'testcell:1:2:0', 'save:' + szFightFile, 'faults',
																 'checkfolder:' + os.path.join(szDirectory, 'LogiCim') + ':' + szFaults]),
			[r'^Import .*: imported$', r'^Save .*: saved$', r'^Faults node: \+Fight$', r'^Faults node:   \+IC1 pin 4: Y and IC2\'s Y fight until the next row \(test Both, row 2\)$', r'^Faults: 4, in 2 boards', r'^Check folder .*: written$'],
			[r'Unknown check step', r'ERROR'], asEnv) and bPassed
		if not open(szFaults).read().endswith('\nTests: 1 passed, 0 failed.\n'):
			print('FAIL faults-fight\n    the text file doesn\'t end with how its tests went')
			bPassed = False
		return bPassed
	finally:
		shutil.rmtree(szDirectory, ignore_errors=True)


#The Tests pane: the tests of the circuit simulated, one shown as its table, run whole or a row at a time.
#Checks/Tested.xml: Both is A and B into an AND gate to Y, with the tests Works and Mistaken; Spare has Elsewhere.
def CheckTests(szExecutable):
	szDirectory = tempfile.mkdtemp(prefix='LogicimChecks')
	try:
		szProject = os.path.join(szDirectory, 'Tested.xml')
		shutil.copy(os.path.join(LOGICIM_DIR, '..', 'Checks', 'Tested.xml'), szProject)
		asEnv = {'LOGICIM_SETTINGS': os.path.join(szDirectory, 'Settings.xml'), 'LOGICIM_RECENT': os.path.join(szDirectory, 'RecentProjects.xml')}
		szLoad = 'load:' + szProject
		aszNever = [r'Unknown check step', r'ERROR', r'not run', r'not done']

		#The whole table, with the first row that failed selected and what was wrong with it; the marks go with Stop Test.
		bPassed = Check(szExecutable, 'tests-run', szLoad + ',tests,command:Test.Run,finishtest,test:Elsewhere,test:Mistaken,command:Test.Run,finishtest,tests,command:Test.Stop,tests',
			[r'^Test shown: Works$', r'^Test columns: 6, rows: 3, selected: -1 -1$', r'^Test pins: \[A\] \[B\] \[Y\]$', r'^Test row: \[1\] \[0\] \[0\] \[L\] \[\] \[Neither\]$', r'^Test message: $',
			 r'^Test: Passed$', r'^Test Elsewhere: none$', r'^Test Mistaken: selected$', r'^Test: Row 2: Y is 0 and should be H$',
			 r'^Test columns: 6, rows: 3, selected: 1 1$', r'^Test row: \[1\] \[1\] \[1\] \[H\] ', r'^Test row: \[2\] \[\] \[0\] \[0, not H\] ', r'^Test row: \[3\] \[0\] \[\] \[0, not H\] ',
			 r'^Test row: \[2\] \[\] \[0\] \[H\] ', r'^Test message: $'],
			aszNever, asEnv)

		#A row at a time, on to the row selected, and from the start again after the last.
		bPassed = Check(szExecutable, 'tests-rows', szLoad + ',command:Test.RunRow,finishtest,tests,testcell:2:1,command:Test.RunToRow,finishtest,command:Test.RunRow,finishtest',
			[r'^Test: Passed so far: 1 of 3 rows$', r'selected: 0 1$', r'^Test: Passed$', r'^Test: Passed so far: 1 of 3 rows$'],
			aszNever, asEnv) and bPassed

		#Edited: a cell that can't be read is kept and told of, a time that isn't one isn't, and undo takes each back.
		bPassed = Check(szExecutable, 'tests-edit', szLoad + ','.join(['', 'testcell:0:3:Q', 'tests', 'command:Test.Run', 'finishtest', 'testcell:0:3:H', 'testcell:1:4:soon', 'tests', 'testcell:1:4:20',
				'testcell:1:5:After', 'command:Test.AddRow', 'testcell:2:1:0', 'tests', 'command:Edit.Undo', 'command:Edit.Undo', 'tests', 'testcell:0:1', 'command:Test.RemoveRow', 'tests']),
			[r'^Test row: \[1\] \[0\] \[0\] \[Q\] ', r"^Test message: Q isn't ", r"^Test: It can't be run: Row 1, Y: Q isn't ",
			 r'^Test row: \[1\] \[0\] \[0\] \[H\] ', r'^Test row: \[2\] \[1\] \[\] \[L\] \[\] \[\]$', r"^Test message: soon isn't a time in nanoseconds$",
			 r'^Test columns: 6, rows: 4, selected: 2 1$', r'^Test row: \[2\] \[1\] \[\] \[L\] \[20\] \[After\]$', r'^Test row: \[3\] \[0\] \[\] \[\] \[\] \[\]$', r'^Test row: \[4\] \[\] \[1\] \[H\] \[\] \[Both\]$',
			 r'^Test columns: 6, rows: 3, ', r'^Test columns: 6, rows: 2, ', r'^Test row: \[1\] \[1\] \[\] \[L\] \[20\] \[After\]$'],
			aszNever, asEnv) and bPassed

		#Its columns, and the tests themselves; saved, they are there when the file is loaded again.
		bPassed = Check(szExecutable, 'tests-made', szLoad + ','.join(['', 'newtest:Works', 'newtest:', 'newtest:Fresh', 'tests', 'testcolumn:new:Q:3.3', 'testcolumn:new:A:none', 'testcolumn:new:A:2.7', 'testcell:0:3',
				'command:Test.RemoveColumn', 'testcell:0:2', 'testcolumn:change:Y:3.3', 'tests', 'renametest:Works', 'renametest:Fresher', 'test:Works', 'command:Test.Remove', 'tests', 'save:' + szProject, szLoad, 'test:Works', 'test:Fresher', 'tests']),
			[r'^New test Works: The file has a test of that name\.$', r'^New test : It needs a name\.$', r'^New test Fresh: added$', r'^Test columns: 6, rows: 1, ',
			 r"^Test column new:Q:3\.3: Q isn't a pin of the circuit\.$", r"^Test column new:A:none: none isn't a voltage\.$", r'^Test column new:A:2\.7: done$',
			 r'^Test column change:Y:3\.3: done$', r'^Test columns: 6, rows: 1, ', r'^Rename test Works: The file has a test of that name\.$', r'^Rename test Fresher: renamed$', r'^Test Works: selected$',
			 r'^Test shown: Mistaken$', r'^Save .*: saved$', r'^Test Works: none$', r'^Test Fresher: selected$', r'^Test columns: 6, rows: 1, '],
			[r'Unknown check step', r'ERROR', r'not run'], asEnv) and bPassed

		#The parts a test can have otherwise: a memory's file, from the test's folder or in full, and a reset's time.
		szParts = os.path.join(szDirectory, 'Parts.xml')
		sText = open(os.path.join(LOGICIM_DIR, '..', 'Checks', 'Tested.xml')).read()
		sPlaced = '<%s name="%s" x="%d" y="40" rotation="East" family="LVC" explicitPowerPorts="false" %s/>'
		sText = sText.replace('<Circuit type="Both">', '<Circuit type="Both">' + sPlaced % ('Memory', 'IC1', 0, 'partNumber="SST39VF010-70-4I-WHE"') + sPlaced % ('ResetSupervisor', 'IC2', 60, 'tripVoltage="4.35" resetTime="150000000"'))
		sText = sText.replace('<Test name="Works" circuit="Both">', '<Test name="Works" circuit="Both"><Part path="U9/IC1" contents="Gone.bin"/>')
		open(szParts, 'w').write(sText)
		open(os.path.join(szDirectory, 'Rom.bin'), 'w').write('Rom')
		bPassed = Check(szExecutable, 'tests-parts', ','.join(['load:' + szParts, 'test:Works', 'tests', 'testpart:2:2', 'testpart:0:2:Rom.bin', 'testpart:1:2:soon', 'testpart:1:2:1000', 'tests',
				'testpart:0:2:None.bin', 'tests', 'command:Edit.Undo', 'save:' + szParts, 'load:' + szParts, 'test:Works', 'tests', 'testpart:1:2:', 'tests']),
			[r'^Test part: \[IC1\] \[Program file\] \[\]$', r'^Test part: \[IC2\] \[Reset time \(ns\)\] \[\]$', r'^Test part: \[U9/IC1\] \[Not in the circuit\] \[Gone\.bin\]$',
			 r'^Test part: \[IC1\] \[Program file\] \[Rom\.bin\]$', r'^Test part: \[IC2\] \[Reset time \(ns\)\] \[1000\]$', r'^Test part: \[IC1\] \[Program file\] \[None\.bin\]$',
			 r'^Test message: There is no file .*None\.bin$', r'^Save .*: saved$', r'^Test part: \[IC1\] \[Program file\] \[Rom\.bin\]$', r'^Test part: \[IC2\] \[Reset time \(ns\)\] \[1000\]$',
			 r'^Test part: \[IC2\] \[Reset time \(ns\)\] \[\]$'],
			[r'Unknown check step', r'not run', r'not done'], asEnv) and bPassed
		if ('contents="Rom.bin"' not in open(szParts).read()) or ('resetTime="1000"' not in open(szParts).read()):
			print('FAIL tests-parts\n    the saved test hasn\'t the parts')
			bPassed = False
		os.remove(szParts)

		#Every file's under a folder, written to a text file.
		shutil.copy(os.path.join(LOGICIM_DIR, '..', 'Checks', 'Tested.xml'), szProject)
		szReport = os.path.join(szDirectory, 'Tests.txt')
		bPassed = Check(szExecutable, 'tests-folder', 'testfolder:%s:%s' % (szDirectory, szReport),
			[r"^Tests: 1 passed, 1 failed, 1 couldn't be run\.$", r'^Test folder .*: written$'],
			aszNever, asEnv) and bPassed
		if (not os.path.exists(szReport)) or ('Row 3: Y is 0 and should be H' not in open(szReport).read()):
			print('FAIL tests-folder\n    the report has no row that failed')
			bPassed = False
		return bPassed
	finally:
		shutil.rmtree(szDirectory, ignore_errors=True)


#The tool windows are dock panes around the circuit, the one document; their layout is kept in LOGICIM_LAYOUT and read
#back the next time, and Reset Window Layout puts them back.  A scripted run without LOGICIM_LAYOUT keeps none.
def CheckDockLayout(szExecutable):
	szDirectory = tempfile.mkdtemp(prefix='LogicimChecks')
	try:
		szLayout = os.path.join(szDirectory, 'Layout.xml')
		asEnv = {'LOGICIM_LAYOUT': szLayout, 'LOGICIM_SETTINGS': os.path.join(szDirectory, 'Settings.xml'), 'LOGICIM_RECENT': os.path.join(szDirectory, 'RecentProjects.xml')}
		bPassed = Check(szExecutable, 'dock-layout', 'panes,hide:Simulation,panes,savelayout',
			[r'^Panes: 5$', r'^Pane Circuit \[Main\]: shown$', r'^Pane Subcircuits \[Subcircuits\]: shown$', r'^Pane Simulation \[Simulation\]: shown$', r'^Pane Faults \[Faults\]: hidden$', r'^Pane Tests \[Tests\]: hidden$',
			 r'^Hid Simulation$', r'^Pane Simulation \[Simulation\]: hidden$', r'^Layout: saved$'],
			[r'Unknown check step', r'No pane'], asEnv)
		if not os.path.exists(szLayout):
			print('FAIL dock-layout\n    no layout was written')
			bPassed = False
		bPassed = Check(szExecutable, 'dock-layout-read', 'panes,resetlayout,panes',
			[r'^Pane Subcircuits \[Subcircuits\]: shown$', r'^Pane Simulation \[Simulation\]: hidden$',
			 r'^Layout reset$', r'^Pane Simulation \[Simulation\]: shown$'],
			[r'Unknown check step'], asEnv) and bPassed

		#A layout from before the Simulation pane, with the Simulations pane it replaced: the new pane is laid out as it
		#starts.
		szText = open(szLayout).read().replace('"Simulation"', '"Simulations"')
		open(szLayout, 'w').write(szText)
		bPassed = Check(szExecutable, 'dock-layout-old', 'panes',
			[r'^Panes: 5$', r'^Pane Simulation \[Simulation\]: shown$'], [r'ERROR'], asEnv) and bPassed
		if os.path.exists(szLayout):
			os.remove(szLayout)
		bPassed = Check(szExecutable, 'dock-layout-scripted', 'hide:Subcircuits,savelayout',
			[r'^Hid Subcircuits$', r'^Layout: saved$'],
			[], {'HOME': szDirectory, 'APPDATA': szDirectory}) and bPassed
		if os.path.exists(szLayout) or os.path.exists(os.path.join(szDirectory, '.config')) or os.path.exists(os.path.join(szDirectory, 'LogiCim')):
			print('FAIL dock-layout-scripted\n    a layout was written')
			bPassed = False
		return bPassed
	finally:
		shutil.rmtree(szDirectory, ignore_errors=True)


#File, Settings' Keymap: a key given to a command is bound and kept in LOGICIM_KEYMAP, read back the next time, and a
#key moved from another command leaves it.  A scripted run without LOGICIM_KEYMAP keeps none.
def CheckKeymap(szExecutable):
	szDirectory = tempfile.mkdtemp(prefix='LogicimChecks')
	try:
		szKeymap = os.path.join(szDirectory, 'Keymap.xml')
		asEnv = {'LOGICIM_KEYMAP': szKeymap, 'LOGICIM_SETTINGS': os.path.join(szDirectory, 'Settings.xml'), 'LOGICIM_RECENT': os.path.join(szDirectory, 'RecentProjects.xml'),
				 'LOGICIM_KEYMAP_EDITS': 'select:View.ZoomIn;add:Control+Alt+I;select:View.ZoomOut;add:Control+Alt+S'}
		bPassed = Check(szExecutable, 'keymap-edit', 'keymap,commands',
			[r'^Keymap: Ctrl\+Alt\+I is free\.$', r'^Keymap: kept$',
			 r'^Command: View\.ZoomIn \[Control\+Alt\+I\] bound$', r'^Command: View\.ZoomOut \[Control\+Alt\+S\] bound$'],
			[r'Unknown check step', r'^Command: File\.Settings \[Control\+Alt\+S\]'], asEnv)
		if not os.path.exists(szKeymap):
			print('FAIL keymap-edit\n    no keymap was written')
			bPassed = False
		del asEnv['LOGICIM_KEYMAP_EDITS']
		bPassed = Check(szExecutable, 'keymap-read', 'commands',
			[r'^Command: View\.ZoomIn \[Control\+Alt\+I\] bound$', r'^Command: View\.ZoomOut \[Control\+Alt\+S\] bound$', r'^Command: File\.Settings$'],
			[], asEnv) and bPassed
		os.remove(szKeymap)
		bPassed = Check(szExecutable, 'keymap-scripted', 'keymap,commands',
			[r'^Keymap: kept$', r'^Command: View\.ZoomIn \[Control\+Alt\+I\] bound$'],
			[], {'HOME': szDirectory, 'APPDATA': szDirectory, 'LOGICIM_KEYMAP_EDITS': 'select:View.ZoomIn;add:Control+Alt+I'}) and bPassed
		if os.path.exists(szKeymap) or os.path.exists(os.path.join(szDirectory, '.config')) or os.path.exists(os.path.join(szDirectory, 'LogiCim')):
			print('FAIL keymap-scripted\n    a keymap was written')
			bPassed = False

		#Settings' Keymap doesn't list the components' commands, their keys being the chooser's, but a key given there that
		#one has still moves from it.
		bPassed = Check(szExecutable, 'keymap-unlisted', 'keymap,keys:Circuit:Shift+A',
			[r'^Keymap row: Edit\.RotateLeft ', r'^Keymap row: Place\.Splitter ', r'^Keymap: Shift\+A moves here from Place: Add AND Gate\.$',
			 r'^Keymap: kept$', r'^Keys Shift\+A in Circuit: Edit\.Move$'],
			[r'^Keymap row: Place\.AndGate', r'^Keymap row: Place\.Logic74', r'Unknown check step'],
			{'HOME': szDirectory, 'APPDATA': szDirectory, 'LOGICIM_KEYMAP_EDITS': 'show;select:Edit.Move;add:Circuit:Shift+A'}) and bPassed

		#The component chooser's shortcut: the selected component's Place command's keys, given as Settings' Keymap gives
		#them, bound and kept when it closes, and read back the next time.
		asEnv = {'LOGICIM_KEYMAP': szKeymap, 'LOGICIM_SETTINGS': os.path.join(szDirectory, 'Settings.xml'), 'LOGICIM_RECENT': os.path.join(szDirectory, 'RecentProjects.xml'),
				 'LOGICIM_CHOOSER_EDITS': 'select:AndGate;show;add:Shift+O;show;select:OrGate;show;select:Adder;add:Control+Alt+D;show;add:Global:Shift+Q;add:Global:Control+Alt+S;select:Splitter;remove;show'}
		bPassed = Check(szExecutable, 'chooser-keys', 'chooser,commands',
			[r'^Chooser: AndGate Shortcut: Shift\+A \(Circuit\)$', r'^Chooser: Shift\+O moves here from Add OR Gate\.$',
			 r'^Chooser: AndGate Shortcut: Shift\+A \(Circuit\), Shift\+O \(Circuit\)$', r'^Chooser: OrGate Shortcut: none$',
			 r'^Chooser: Ctrl\+Alt\+D is free\.$', r'^Chooser: Adder Shortcut: Ctrl\+Alt\+D \(Circuit\)$',
			 r'^Chooser: Shift\+Q types a character: add Ctrl or Alt\.$', r'^Chooser: Ctrl\+Alt\+S moves here from Settings\.$',
			 r'^Chooser: Splitter Shortcut: none$', r'^Chooser: closed$',
			 r'^Command: Place\.Splitter$', r'^Command: File\.Settings$', r'^Command: Place\.AndGate \[Shift\+A \(Circuit\)\] bound$',
			 r'^Command: Place\.OrGate$', r'^Command: Place\.Adder \[Control\+Alt\+S\] bound$'],
			[r'Unknown check step', r'NOT BOUND'], asEnv) and bPassed
		del asEnv['LOGICIM_CHOOSER_EDITS']
		bPassed = Check(szExecutable, 'chooser-keys-read', 'keys:Circuit:Shift+O,keys:Circuit:Control+Alt+D,keys:Circuit:Control+Alt+S,keys:Circuit:Shift+S',
			[r'^Keys Shift\+O in Circuit: Place\.AndGate$', r'^Keys Control\+Alt\+D in Circuit: Place\.Adder$',
			 r'^Keys Control\+Alt\+S in Circuit: Place\.Adder$', r'^Keys Shift\+S in Circuit: none$'],
			[], asEnv) and bPassed
		return bPassed
	finally:
		shutil.rmtree(szDirectory, ignore_errors=True)


#A subcircuit's placing keys are the project's: read with it (one another command has is dropped without saying), given
#in the component chooser as a change that can be undone, and saved with it.  The keymap doesn't keep them.
def CheckSubcircuitKeys(szExecutable):
	szDirectory = tempfile.mkdtemp(prefix='LogicimChecks')
	try:
		szProject = os.path.join(szDirectory, 'Project.xml')
		szSaved = os.path.join(szDirectory, 'Saved.xml')
		szKeymap = os.path.join(szDirectory, 'Keymap.xml')
		with open(szProject, 'w') as cFile:
			cFile.write('<?xml version="1.0" encoding="UTF-8"?>\n<Logicim version="2">\n  <Editor circuit="Main" rotation="East"/>\n  <Circuits>\n'
						'    <Circuit type="Main"/>\n    <Circuit type="Half Adder" placeKeys="Circuit:Shift+H;Circuit:Shift+A;Global:Control+Alt+H"/>\n'
						'  </Circuits>\n</Logicim>\n')
		asEnv = {'LOGICIM_KEYMAP': szKeymap, 'LOGICIM_SETTINGS': os.path.join(szDirectory, 'Settings.xml'), 'LOGICIM_RECENT': os.path.join(szDirectory, 'RecentProjects.xml'),
				 'LOGICIM_CHOOSER_EDITS': 'select:Half Adder;show;add:Shift+J;show'}
		bPassed = Check(szExecutable, 'subcircuit-keys', ','.join(['load:' + szProject, 'keys:Circuit:Shift+H', 'keys:Circuit:Shift+A', 'keys:Global:Control+Alt+H', 'modified',
																	'chooser', 'modified', 'keys:Circuit:Shift+J', 'command:Edit.Undo', 'keys:Circuit:Shift+J',
																	'command:Edit.Redo', 'save:' + szSaved, 'commands']),
			[r'^Keys Shift\+H in Circuit: Place\.Subcircuit\.Half Adder$', r'^Keys Shift\+A in Circuit: Place\.AndGate$',
			 r'^Keys Control\+Alt\+H in Global: Place\.Subcircuit\.Half Adder$', r'^Modified: no$',
			 r'^Chooser: Half Adder Shortcut: Shift\+H \(Circuit\), Ctrl\+Alt\+H$', r'^Chooser: Shift\+J is free\.$',
			 r'^Chooser: Half Adder Shortcut: Shift\+H \(Circuit\), Ctrl\+Alt\+H, Shift\+J \(Circuit\)$', r'^Chooser: closed$', r'^Modified: yes$',
			 r'^Keys Shift\+J in Circuit: Place\.Subcircuit\.Half Adder$', r'^Command Edit\.Undo: run$', r'^Keys Shift\+J in Circuit: none$',
			 r'^Command Edit\.Redo: run$', r'^Command: Place\.Subcircuit\.Main$', r'^Command: Place\.Subcircuit\.Half Adder \[Control\+Alt\+H\] bound$'],
			[r'Unknown check step', r'NOT BOUND', r'not run'], asEnv)
		if bPassed and not ('placeKeys="Circuit:Shift+H;Global:Control+Alt+H;Circuit:Shift+J"' in open(szSaved).read()):
			print('FAIL subcircuit-keys\n    the saved project hasn\'t the keys')
			bPassed = False
		if bPassed and ('Half Adder' in open(szKeymap).read()):
			print('FAIL subcircuit-keys\n    the keymap kept a subcircuit\'s keys')
			bPassed = False
		return bPassed
	finally:
		shutil.rmtree(szDirectory, ignore_errors=True)


#A switch in the simulation is opened and closed from the canvas's menu, the contact nearest to the pointer, which changes
#nothing in the project.
def CheckSwitches(szExecutable):
	szDirectory = tempfile.mkdtemp(prefix='LogicimChecks')
	try:
		szProject = os.path.join(szDirectory, 'Project.xml')
		with open(szProject, 'w') as cFile:
			cFile.write('<?xml version="1.0" encoding="UTF-8"?>\n<Logicim version="2">\n  <Editor circuit="Main" rotation="East"/>\n  <Circuits>\n    <Circuit type="Main">\n'
						'      <Switch name="S1" x="0" y="0" rotation="East" contacts="1" closed="0"/>\n'
						'      <Switch name="S2" x="20" y="0" rotation="East" contacts="4" closed="2"/>\n'
						'    </Circuit>\n  </Circuits>\n</Logicim>\n')
		return Check(szExecutable, 'switches', ','.join(['load:' + szProject, 'canvasmenu:0:0', 'canvasmenu:0:0', 'canvasmenu:0:0', 'canvasmenu:20.5:2', 'canvasmenu:20:4', 'canvasmenu:20.5:2', 'canvasmenu:40:40', 'modified']),
			[r'^Canvas menu at 0:0: \[Close Switch\] \[Properties\]$', r'^Canvas menu at 0:0: \[Open Switch\]', r'^Canvas menu at 0:0: \[Close Switch\]',
			 r'^Canvas menu at 20.5:2: \[Open Contact 2\] \[Properties\]$', r'^Canvas menu at 20:4: \[Close Contact 3\]', r'^Canvas menu at 20.5:2: \[Close Contact 2\]',
			 r'^Canvas menu at 40:40:$', r'^Modified: no$'], [])
	finally:
		shutil.rmtree(szDirectory, ignore_errors=True)


#Rename Subcircuit (Shift+F6): what it renames follows the keys (the Subcircuits tree's selection, which also goes to it,
#else the circuit edited) and the menu it's chosen from (the tree's node, the tab's circuit).  A name that won't do is refused, saying why.
#Renamed, the subcircuit's tabs and Back's places follow it, and so do its placing keys, kept by the project and saved
#with it; undo and redo take the rename back and forward, the tabs and keys with it.  The top circuit can be renamed too.
def CheckRenameSubcircuit(szExecutable):
	szDirectory = tempfile.mkdtemp(prefix='LogicimChecks')
	try:
		szProject = os.path.join(szDirectory, 'Project.xml')
		szSaved = os.path.join(szDirectory, 'Saved.xml')
		szKeymap = os.path.join(szDirectory, 'Keymap.xml')
		with open(szProject, 'w') as cFile:
			cFile.write('<?xml version="1.0" encoding="UTF-8"?>\n<Logicim version="2">\n  <Editor circuit="Main" rotation="East"/>\n  <Circuits>\n'
						'    <Circuit type="Main"/>\n    <Circuit type="Half Adder" placeKeys="Circuit:Shift+H;Global:Control+Alt+H"/>\n'
						'  </Circuits>\n</Logicim>\n')
		asEnv = {'LOGICIM_KEYMAP': szKeymap, 'LOGICIM_SETTINGS': os.path.join(szDirectory, 'Settings.xml'), 'LOGICIM_RECENT': os.path.join(szDirectory, 'RecentProjects.xml')}
		bPassed = Check(szExecutable, 'rename-subcircuit', ','.join(['load:' + szProject, 'keys:Global:Shift+F6', 'newtab:Half Adder:', 'activatetab:0',
																	  'renametarget:focus', 'focus:subcircuits', 'subselect:1', 'renametarget:focus', 'showplace:Main:',
																	  'focus:canvas', 'renametarget:focus', 'renametarget:subcircuits:1', 'renametarget:tab:1',
																	  'rename:Half Adder:Main', 'rename:Half Adder:', 'rename:Missing:Other', 'modified',
																	  'rename:Half Adder:Adder', 'modified', 'tabs', 'history', 'keys:Circuit:Shift+H', 'keys:Global:Control+Alt+H',
																	  'commands', 'command:Edit.Undo', 'tabs', 'history', 'keys:Circuit:Shift+H', 'command:Edit.Redo', 'tabs',
																	  'keys:Circuit:Shift+H', 'rename:Main:Top', 'tabs', 'place', 'simtree', 'save:' + szSaved, 'load:' + szSaved, 'place']),
			[r'^Keys Shift\+F6 in Global: Edit\.RenameSubcircuit$',
			 r'^Rename target focus: Main$', r'^Focus subcircuits: given$', r'^Subcircuits node 1: selected$', r'^Rename target focus: Half Adder$',
			 r'^Focus canvas: given$', r'^Rename target focus: Main$', r'^Rename target subcircuits:1: Half Adder$', r'^Rename target tab:1: Half Adder$',
			 r'^Rename Half Adder to Main: There is already a subcircuit called Main\.$', r'^Rename Half Adder to : A subcircuit needs a name\.$',
			 r'^Rename Missing to Other: There is no subcircuit called Missing\.$', r'^Modified: no$',
			 r'^Rename Half Adder to Adder: renamed$', r'^Modified: yes$', r'^Tab 0: Main \[Main\] \*$', r'^Tab 1: Adder \[Adder\]$',
			 r'^History: back \[(?!.*Half Adder).*Adder', r'^Keys Shift\+H in Circuit: Place\.Subcircuit\.Adder$', r'^Keys Control\+Alt\+H in Global: Place\.Subcircuit\.Adder$',
			 r'^Command: Place\.Subcircuit\.Adder \[Control\+Alt\+H\] bound$', r'^Command Edit\.Undo: run$', r'^Tab 1: Half Adder \[Half Adder\]$',
			 r'^History: back \[.*Half Adder', r'^Keys Shift\+H in Circuit: Place\.Subcircuit\.Half Adder$', r'^Command Edit\.Redo: run$',
			 r'^Tab 1: Adder \[Adder\]$', r'^Keys Shift\+H in Circuit: Place\.Subcircuit\.Adder$', r'^Rename Main to Top: renamed$',
			 r'^Tab 0: Top \[Top\] \*$', r'^Place: Top \(Top\)$', r'^Simulation node: \+?Top \*$', r'^Load .*: loaded$', r'^Place: Top \(Top\)$'],
			[r'Unknown check step', r'NOT BOUND', r'not run', r'Place\.Subcircuit\.Half Adder \[', r'ERROR'], asEnv)
		if bPassed:
			szText = open(szSaved).read()
			if not ('<Circuit type="Adder" placeKeys="Circuit:Shift+H;Global:Control+Alt+H"' in szText) or ('Half Adder' in szText) or not ('<Circuit type="Top"' in szText):
				print('FAIL rename-subcircuit\n    the saved project hasn\'t the new names, or the keys on the renamed subcircuit')
				bPassed = False
		if bPassed and os.path.exists(szKeymap) and ('Adder' in open(szKeymap).read()):
			print('FAIL rename-subcircuit\n    the keymap kept a subcircuit\'s keys')
			bPassed = False
		return bPassed
	finally:
		shutil.rmtree(szDirectory, ignore_errors=True)


#Tabs: each a place of its own, the one edited moving the editor there (a step for Back); the first stays open; the
#tabs, and which is edited, are saved with the project and come back with it, each at its place whichever is edited;
#moving between them isn't a change.
def CheckTabs(szExecutable):
	szDirectory = tempfile.mkdtemp(prefix='LogicimChecks')
	try:
		szSaved = os.path.join(szDirectory, 'Tabs.xml')
		szFirst = os.path.join(szDirectory, 'First.xml')
		bPassed = Check(szExecutable, 'tabs', ','.join(['load:../Checks/Nested.xml', 'tabs', 'newtab:Main:1/1', 'tabs', 'place', 'activatetab:0', 'tabs', 'place',
														'activatetab:1', 'place', 'showplace:Main:0', 'tabs', 'history', 'modified', 'save:' + szSaved,
														'closetab:0', 'closetab:1', 'tabs', 'place', 'load:' + szSaved, 'tabs', 'place', 'activatetab:0', 'place',
														'save:' + szFirst, 'load:' + szFirst, 'tabs', 'place', 'new', 'tabs']),
			[r'^Tabs: 1$', r'^Tab 0: Main \[[^]]*\] \*$', r'^New tab Main:1/1$', r'^Tabs: 2$', r'^Tab 0: Main \[[^]]*\]$', r'^Tab 1: Gate in U3 \[[^]]*\] \*$', r'^Place: Main 1:U2/1:U3 \(Gate\)$',
			 r'^Tab 0: Main \[[^]]*\] \*$', r'^Tab 1: Gate in U3 \[[^]]*\]$', r'^Place: Main \(Main\)$', r'^Place: Main 1:U2/1:U3 \(Gate\)$', r'^Tab 1: Board in U1 \[[^]]*\] \*$',
			 r'^History: back \[Main 1:U2/1:U3, Main, Main 1:U2/1:U3, Main\] forward \[\]$', r'^Modified: no$', r'^Close tab 0: kept$', r'^Close tab 1: closed$',
			 r'^Tabs: 1$', r'^Place: Main \(Main\)$', r'^Tabs: 2$', r'^Tab 1: Board in U1 \[[^]]*\] \*$', r'^Place: Main 0:U1 \(Board\)$', r'^Place: Main \(Main\)$',
			 r'^Load .*First\.xml: loaded$', r'^Tabs: 2$', r'^Tab 0: Main \[[^]]*\] \*$', r'^Tab 1: Board in U1 \[[^]]*\]$', r'^Place: Main \(Main\)$', r'^Tabs: 1$'],
			[r'Unknown check step', r'ERROR'])
		if bPassed and ('activeTab="1"' not in open(szSaved).read()):
			print('FAIL tabs\n    the saved project hasn\'t its tabs')
			bPassed = False
		return bPassed
	finally:
		shutil.rmtree(szDirectory, ignore_errors=True)


#A schematic that draws a board twice (the reference B and a number makes a symbol a board's): B1 names a schematic
#that isn't there and B2 names none.
FAULTY_SCHEMATIC = """(kicad_sch (version 20250114) (generator "eeschema") (uuid "root") (paper "A4")
	(lib_symbols
		(symbol "Test:Board" (exclude_from_sim no) (in_bom yes) (on_board yes)
			(property "Reference" "B" (at 0 7.62 0) (effects (font (size 1.27 1.27))))
			(property "Value" "Board" (at 0 -7.62 0) (effects (font (size 1.27 1.27))))
			(symbol "Board_0_1"
				(rectangle (start -5.08 5.08) (end 5.08 -5.08) (stroke (width 0) (type default)) (fill (type none))))
			(symbol "Board_1_1"
				(pin input line (at -7.62 0 0) (length 2.54) (name "A" (effects (font (size 1.27 1.27)))) (number "1" (effects (font (size 1.27 1.27)))))
				(pin output line (at 7.62 0 180) (length 2.54) (name "Y" (effects (font (size 1.27 1.27)))) (number "2" (effects (font (size 1.27 1.27))))))))
	(symbol (lib_id "Test:Board") (at 50.8 50.8 0) (unit 1) (exclude_from_sim no) (in_bom yes) (on_board yes) (dnp no) (uuid "b1")
		(property "Reference" "B1" (at 50.8 43.18 0) (effects (font (size 1.27 1.27))))
		(property "Value" "Board" (at 50.8 58.42 0) (effects (font (size 1.27 1.27))))
		(property "Schematic" "Missing.kicad_sch" (at 50.8 50.8 0) (effects (font (size 1.27 1.27)) (hide yes)))
		(pin "1" (uuid "b1p1")) (pin "2" (uuid "b1p2"))
		(instances (project "Faulty" (path "/root" (reference "B1") (unit 1)))))
	(symbol (lib_id "Test:Board") (at 101.6 50.8 0) (unit 1) (exclude_from_sim no) (in_bom yes) (on_board yes) (dnp no) (uuid "b2")
		(property "Reference" "B2" (at 101.6 43.18 0) (effects (font (size 1.27 1.27))))
		(property "Value" "Board" (at 101.6 58.42 0) (effects (font (size 1.27 1.27))))
		(pin "1" (uuid "b2p1")) (pin "2" (uuid "b2p2"))
		(instances (project "Faulty" (path "/root" (reference "B2") (unit 1)))))
	(sheet_instances (path "/" (page "1"))))
"""


#An import says which boards drawn on the schematic it couldn't make whole, and why: printed here, as a scripted run
#shows no window; with one it is a message dialog.  KiCad's settings aren't this machine's (HOME, APPDATA,
#XDG_CONFIG_HOME), so there is no symbol library table to find B2's library in.  A schematic with nothing wrong says
#nothing.  An import cancelled says them too: they're known once its circuits are built.
def CheckImportFaults(szExecutable):
	szDirectory = tempfile.mkdtemp(prefix='LogicimChecks')
	try:
		szSchematic = os.path.join(szDirectory, 'Faulty.kicad_sch')
		with open(szSchematic, 'w') as cFile:
			cFile.write(FAULTY_SCHEMATIC)
		szEmpty = os.path.join(szDirectory, 'Empty.kicad_sch')
		with open(szEmpty, 'w') as cFile:
			cFile.write('(kicad_sch (version 20250114) (generator "eeschema") (uuid "root") (paper "A4"))\n')
		E = re.escape
		asEnv = {'HOME': szDirectory, 'APPDATA': szDirectory, 'XDG_CONFIG_HOME': szDirectory, 'LOGICIM_SETTINGS': os.path.join(szDirectory, 'Settings.xml')}

		aszFaults = [r'^Import faults:$',
			 r"^Board symbols whose library wasn't found, left as placeholders: 1$",
			 r"^    B2 \(Test:Board\) on Faulty: its library isn't in a symbol library table$",
			 r"^Boards whose schematic isn't there or couldn't be read, left as placeholders: 1$",
			 r'^    B1 \(Test:Board\) on Faulty: Missing\.kicad_sch$']
		bPassed = Check(szExecutable, 'import-faults', 'import:' + szSchematic + ',cancelimport:' + szSchematic,
			aszFaults + [r'^Import %s: imported$' % E(szSchematic)] + aszFaults + [r'^Cancelled import %s: not imported$' % E(szSchematic)],
			[r'Unknown check step'], asEnv)
		return Check(szExecutable, 'import-no-faults', 'import:' + szEmpty,
			[r'^Import %s: imported$' % E(szEmpty)],
			[r'Unknown check step', r'^Import faults:'], asEnv) and bPassed
	finally:
		shutil.rmtree(szDirectory, ignore_errors=True)


#A project that includes another's file (see CCircuitViews): its main circuit is a subcircuit, shown with its file's name in
#the tabs, Go To and the window's title, and offered by the component chooser, which offers none of its other circuits.
#Entered and changed, a save writes its file.  A file that isn't there is said and its instance kept.
def CheckIncludedFiles(szExecutable):
	szDirectory = tempfile.mkdtemp(prefix='LogicimChecks')
	try:
		os.mkdir(os.path.join(szDirectory, 'Boards'))
		szBoard = os.path.join(szDirectory, 'Boards', 'Clock.xml')
		szProject = os.path.join(szDirectory, 'Computer.xml')
		szSaved = os.path.join(szDirectory, 'Saved.xml')
		szPin = ('<Pin name="IN" x="0" y="0" rotation="East" family="LVC" explicitPowerPorts="false" bitWidth="1" radix="hexadecimal" left="-2" top="-1" right="0" bottom="1" '
				 'alignment="left" anchour="negative" weight="0" inverting="false" clockNotch="false"/>')
		with open(szBoard, 'w') as cFile:
			cFile.write('<?xml version="1.0" encoding="UTF-8"?>\n<Logicim version="2">\n  <Circuits>\n    <Circuit type="Clock">\n      ' + szPin +
						'\n      <Subcircuit name="U3" x="10" y="0" rotation="East" type="Cell" left="-3" top="-3" right="2" bottom="3" typeY="-1.3" commentY="0.2" nameY="1.5" pinSpacing="2"/>\n    </Circuit>\n    <Circuit type="Cell">\n      ' + szPin + '\n    </Circuit>\n  </Circuits>\n</Logicim>\n')
		with open(szProject, 'w') as cFile:
			cFile.write('<?xml version="1.0" encoding="UTF-8"?>\n<Logicim version="2">\n  <Editor circuit="Main" rotation="East"/>\n  <Circuits>\n    <Include file="Boards/Clock.xml"/>\n'
						'    <Circuit type="Main">\n      <Subcircuit name="U1" x="0" y="0" rotation="East" type="Clock" file="Boards/Clock.xml" left="-3" top="-3" right="2" bottom="3" typeY="-1.3" commentY="0.2" nameY="1.5" pinSpacing="2">'
						'<Pins><Pin name="IN" alignment="left" anchour="negative" weight="0"/></Pins></Subcircuit>\n    </Circuit>\n  </Circuits>\n</Logicim>\n')
		asEnv = {'LOGICIM_SETTINGS': os.path.join(szDirectory, 'Settings.xml'),
				 'LOGICIM_RECENT': os.path.join(szDirectory, 'RecentProjects.xml')}
		bPassed = Check(szExecutable, 'included-files', ','.join(['title', 'load:' + szProject, 'title', 'subcircuits', 'simtree', 'modified', 'goto:2:c', 'newtab:Main:0', 'title', 'tabs',
																  'newsubcircuit:Clock', 'newsubcircuit:Divider', 'title', 'modified', 'save:' + szProject, 'modified', 'title',
																  'showplace:Main:', 'title', 'save:' + szSaved, 'commands']),
			[r'^Title: LogiCim$', r'^Title: Computer\.xml - LogiCim$', r'^Subcircuits tree: 3$', r'^Subcircuits node: \+Main \*$', r'^Subcircuits node:   Clock$',
			 r'^Subcircuits node:     Cell$', r'^Simulation tree: 3$', r'^Simulation node:   U1 \(Clock\)$', r'^Simulation node:     U3 \(Cell\)$', r'^Modified: no$',
			 r'^Go to result: Cell \[Clock\.xml\]$', r'^Go to result: Clock \[Clock\.xml\]$',
			 r'^Title: Clock\.xml in Computer\.xml - LogiCim$', r'^Tab 1: Clock in U1 \[Clock\.xml\] \[Main 0:U1\] \*$',
			 r'^New subcircuit Clock: There is already a subcircuit called Clock\.$', r'^New subcircuit Divider: made$',
			 r'^Title: Clock\.xml in Computer\.xml - LogiCim$', r'^Modified: yes$', r'^Save .*: saved$', r'^Modified: no$', r'^Title: Clock\.xml in Computer\.xml - LogiCim$',
			 r'^Title: Computer\.xml - LogiCim$', r'^Save .*: saved$', r'^Command: Place\.Subcircuit\.Main$'],
			[r'Unknown check step', r'ERROR', r'Place\.Subcircuit\.(?!Main$)', r'^Load messages'], asEnv)
		if bPassed and not ('type="Divider"' in open(szBoard).read()):
			print('FAIL included-files\n    the included file wasn\'t written')
			bPassed = False
		if bPassed and (('Divider' in open(szSaved).read()) or ('<Include file="Boards/Clock.xml"/>' not in open(szSaved).read())):
			print('FAIL included-files\n    the project hasn\'t only the included file\'s path')
			bPassed = False
		#Moved out of the project and added to it: a tab on what moves follows it, there and back by undo.
		szMoved = os.path.join(szDirectory, 'Moved', 'Board.xml')
		bPassed = Check(szExecutable, 'move-to-file', ','.join(['load:../Checks/Nested.xml', 'newtab:Board:', 'activatetab:0', 'movetofile:Main:' + szMoved, 'movetofile:Board:' + szMoved, 'subcircuits',
																 'tabs', 'command:Edit.Undo', 'tabs', 'command:Edit.Redo', 'tabs', 'addfile:' + szMoved, 'addfile:' + szBoard,
																 'subcircuits', 'save:' + szSaved, 'title']),
			[r"^Move Main to .*: Main is the project's main circuit, which stays in its file\.$", r'^Move Board to .*: moved$', r'^Subcircuits node: \+Main \*$', r'^Subcircuits node:   Board$',
			 r'^Subcircuits node:     Gate$', r'^Tab 1: Board \[Board\.xml\] \[.*Board\.xml\|Board\]$', r'^Tab 1: Board \[Board\]$', r'^Tab 1: Board \[Board\.xml\] \[.*Board\.xml\|Board\]$',
			 r'^Add file .*Board\.xml: added$', r'^Add file .*Clock\.xml: added$', r'^Subcircuits node:   Clock$', r'^Save .*: saved$'],
			[r'Unknown check step', r'ERROR'], asEnv) and bPassed
		if bPassed and not (('type="Gate"' in open(szMoved).read()) and ('<Circuit type="Gate"' not in open(szSaved).read()) and ('<Include file="Moved/Board.xml"/>' in open(szSaved).read())):
			print('FAIL move-to-file\n    the subcircuit isn\'t in its own file')
			bPassed = False
		#Taken out of the project with its instance: its tab closes, and undo brings both back.
		bPassed = Check(szExecutable, 'remove-included-file', ','.join(['load:../Checks/Nested.xml', 'movetofile:Board:' + szMoved, 'newtab:' + szMoved + '|Board:', 'removefile:' + szMoved, 'tabs', 'subcircuits',
																		 'removefile:' + szMoved, 'command:Edit.Undo', 'subcircuits']),
			[r'^Move Board to .*: moved$', r'^Remove file .*Board\.xml: removed$', r'^Subcircuits node: Main \*$', r'^Remove file .*Board\.xml: not removed$', r'^Subcircuits node:   Board$'],
			[r'Unknown check step', r'ERROR'], asEnv) and bPassed
		os.remove(szBoard)
		return Check(szExecutable, 'included-file-missing', ','.join(['load:' + szProject, 'simtree', 'save:' + szSaved, 'modified']),
			[r'^Load messages:$', r"^.*Clock\.xml wasn't found: what is placed from it is empty until it is\.$", r'^Load .*: loaded$', r'^Simulation tree: 2$',
			 r'^Simulation node:   U1 \(Clock\)$', r'^Save .*: saved$', r'^Modified: no$'],
			[r'Unknown check step'], asEnv) and (not os.path.exists(szBoard)) and bPassed
	finally:
		shutil.rmtree(szDirectory, ignore_errors=True)


def main():
	szExecutable = os.path.join(ROOT, 'build', 'LogiCimRelease', 'LogiCim')
	aszNames = []
	for szArgument in sys.argv[1:]:
		if os.path.isfile(szArgument):
			szExecutable = os.path.abspath(szArgument)
		else:
			aszNames.append(szArgument)
	iFailed = 0
	for szName, szSteps, aszExpected, aszForbidden in CHECKS:
		if aszNames and (szName not in aszNames):
			continue
		if not Check(szExecutable, szName, szSteps, aszExpected, aszForbidden):
			iFailed += 1
	if (not aszNames) or ('remembered-files' in aszNames):
		if not CheckRememberedFiles(szExecutable):
			iFailed += 1
	if (not aszNames) or ('cancelled-import' in aszNames):
		if not CheckCancelledImport(szExecutable):
			iFailed += 1
	if (not aszNames) or ('faults' in aszNames):
		if not CheckFaults(szExecutable):
			iFailed += 1
	if (not aszNames) or ('board-files' in aszNames):
		if not CheckBoardFiles(szExecutable):
			iFailed += 1
	if (not aszNames) or ('import-faults' in aszNames):
		if not CheckImportFaults(szExecutable):
			iFailed += 1
	if (not aszNames) or ('keymap' in aszNames):
		if not CheckKeymap(szExecutable):
			iFailed += 1
	if (not aszNames) or ('tabs' in aszNames):
		if not CheckTabs(szExecutable):
			iFailed += 1
	if (not aszNames) or ('subcircuit-keys' in aszNames):
		if not CheckSubcircuitKeys(szExecutable):
			iFailed += 1
	if (not aszNames) or ('included-files' in aszNames):
		if not CheckIncludedFiles(szExecutable):
			iFailed += 1
	if (not aszNames) or ('switches' in aszNames):
		if not CheckSwitches(szExecutable):
			iFailed += 1
	if (not aszNames) or ('rename-subcircuit' in aszNames):
		if not CheckRenameSubcircuit(szExecutable):
			iFailed += 1
	if (not aszNames) or ('tests' in aszNames):
		if not CheckTests(szExecutable):
			iFailed += 1
	if (not aszNames) or ('dock-layout' in aszNames):
		if not CheckDockLayout(szExecutable):
			iFailed += 1
	if (not aszNames) or ('project-changes' in aszNames):
		if not CheckProjectChanges(szExecutable):
			iFailed += 1
	if (not aszNames) or ('new-project' in aszNames):
		if not CheckNewProject(szExecutable):
			iFailed += 1
	if (not aszNames) or ('recent-projects' in aszNames):
		if not CheckRecentProjects(szExecutable):
			iFailed += 1
	print('%d failed' % iFailed)
	return 1 if iFailed else 0


if __name__ == '__main__':
	sys.exit(main())
