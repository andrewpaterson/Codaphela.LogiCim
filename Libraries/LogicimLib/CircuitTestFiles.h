/** ---------------- COPYRIGHT NOTICE, DISCLAIMER, and LICENSE ------------- **

Copyright (c) 2026 Andrew Paterson

This file is part of The Codaphela Project: Codaphela LogicimLib

Codaphela LogicimLib is free software: you can redistribute it and/or modify
it under the terms of the GNU Lesser General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Codaphela LogicimLib is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU Lesser General Public License for more details.

You should have received a copy of the GNU Lesser General Public License
along with Codaphela LogicimLib.  If not, see <http://www.gnu.org/licenses/>.

** ------------------------------------------------------------------------ **/
#ifndef __CIRCUIT_TEST_FILES_H__
#define __CIRCUIT_TEST_FILES_H__
#include "BaseLib/ArrayChars.h"
#include "BaseLib/Chars.h"
#include "CircuitEditor.h"
#include "CircuitSignalFaults.h"


//Runs every test in the files under a folder, each file's as it has them, and reports how they went.  A file that is
//included by another is under the folder itself, so its tests are run once.
//
//As with one test, they're run a few events at a time (Step), so that whoever shows a window can say how it's going
//(GetDone).
//
//The faults of the circuits' signals are kept too, by the schematic a circuit was converted from, or by its file if it
//wasn't, as a machine's is (GetSignalFaults).
//CheckPowerUps, before they are run, adds what the circuits' resets leave as it powered up (CCircuitPowerUps).
//Design page: Docs/logicim/design.md
class CCircuitTestFiles : public CObject
{
CONSTRUCTABLE(CCircuitTestFiles);
DESTRUCTABLE(CCircuitTestFiles);
protected:
	CFamilyVoltageConfigurationStore*	mpcFamilies;
	Ptr<CCircuitFonts>					mpFonts;
	Ptr<CCircuitEditor>					mpEditor;  //With the file whose tests are being run, NULL between files.
	CChars								mszFolder;
	CArrayChars							maszFiles;  //Those with a test.
	size								muiFile;
	size								muiTest;
	CChars								mszFailed;  //The report's lines for each kind of result,
	CChars								mszNotRun;
	CChars								mszPassed;
	size								muiFailed;  //and how many tests had it.
	size								muiNotRun;
	size								muiPassed;
	CCircuitSignalFaults				mcSignalFaults;
	bool								mbPowerUps;

public:
	void	Init(const char* szFolder, CFamilyVoltageConfigurationStore* pcFamilies, Ptr<CCircuitFonts> pFonts);
	void	Init(CArrayChars* paszFiles, CFamilyVoltageConfigurationStore* pcFamilies, Ptr<CCircuitFonts> pFonts);
	void	Class(void) override;
	void	Free(void) override;

	void	CheckPowerUps(void);
	bool	Step(size uiEvents);
	void	RunAll(void);

	size	NumFiles(void) const;
	size	GetDone(CChars* pszDoing);
	size	NumFailed(void) const;
	size	NumPassed(void) const;
	size	NumNotRun(void) const;
	void	AppendCounts(CChars* pszDest);
	void	AppendReport(CChars* pszDest);
	CCircuitSignalFaults*	GetSignalFaults(void);

protected:
	bool	OpenFile(void);
	void	AppendTestName(CChars* pszDest, const char* szTest);
	void	AddNotRun(const char* szTest, const char* szWhy);
	void	AddResult(CCircuitTestRun* pcRun);
	void	CheckTestPowerUps(void);
	SCircuitTest*	GetTest(void);
};


#endif // __CIRCUIT_TEST_FILES_H__
