#!/usr/bin/env python3
#A survey of the HCP65's boards: LogiCim imports each schematic under HCP65/Kicad/Computer that draws boards, and a
#board drawn on one that the import couldn't make whole fails it (see CLogicimCircuit::GetImportFaults).  The import
#is LOGICIM_CHECK's cancelimport: step, which builds every board's circuit and lays none out: the faults are known
#by then, and it takes seconds where laying out takes minutes.
#
#  BoardSurvey.py [logicim executable]
#
#The executable defaults to ../../../build/LogiCimRelease/LogiCim, and the HCP65 repository is the one beside this
#one.  The import reads this machine's KiCad settings: KiCad's _658_COMPUTER_ path variable is to be the HCP65
#repository and its global symbol library table is to have the libraries of HCP65/Kicad/Symbols.  Exits non-zero if
#a board fails.
import os, re, sys

sys.dont_write_bytecode = True  #No __pycache__ beside the checks.
import LogicimChecks

BOARDS_DIR = os.path.join(LogicimChecks.ROOT, 'HCP65', 'Kicad', 'Computer')


#The schematics that draw a board: one with a symbol whose reference is B and a number.
def FindBoards():
	aszBoards = []
	for szDirectory, aszDirectories, aszFiles in os.walk(BOARDS_DIR):
		for szFile in aszFiles:
			if szFile.endswith('.kicad_sch'):
				szPath = os.path.join(szDirectory, szFile)
				with open(szPath, encoding='utf-8', errors='replace') as cFile:
					if re.search(r'\(property "Reference" "B\d+"', cFile.read()):
						aszBoards.append(szPath)
	return sorted(aszBoards)


def Survey(szExecutable, szBoard):
	szName = os.path.basename(szBoard)[:-len('.kicad_sch')]
	aszProblems = []
	if ',' in szBoard:
		aszProblems.append('a comma in its path: the steps are separated by them')
		aszLines = []
	else:
		iCode, aszLines = LogicimChecks.Run(szExecutable, 'cancelimport:' + szBoard)
		if iCode != 0:
			aszProblems.append('exited with %d' % iCode)
		if ('Cancelled import %s: not imported' % szBoard) not in aszLines:
			aszProblems.append('the import was not run')
		for szLine in aszLines:
			if re.search(r"couldn't be imported|Unknown check step", szLine):
				aszProblems.append(szLine)
		if 'Import faults:' in aszLines:
			iFirst = aszLines.index('Import faults:') + 1
			iLast = iFirst
			while (iLast < len(aszLines)) and not aszLines[iLast].startswith('Cancelled import '):
				iLast += 1
			aszProblems.extend(aszLines[iFirst:iLast])
	if aszProblems:
		print('FAIL ' + szName)
		for szProblem in aszProblems:
			print('    ' + szProblem)
		return False
	print('pass ' + szName)
	return True


def main():
	szExecutable = os.path.join(LogicimChecks.ROOT, 'build', 'LogiCimRelease', 'LogiCim')
	if len(sys.argv) > 1:
		szExecutable = os.path.abspath(sys.argv[1])
	aszBoards = FindBoards()
	iFailed = 0
	for szBoard in aszBoards:
		if not Survey(szExecutable, szBoard):
			iFailed += 1
	print('%d boards, %d failed' % (len(aszBoards), iFailed))
	return 1 if (iFailed or not aszBoards) else 0


if __name__ == '__main__':
	sys.exit(main())
