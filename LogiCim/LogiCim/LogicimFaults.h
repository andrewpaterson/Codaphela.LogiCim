/** ---------------- COPYRIGHT NOTICE, DISCLAIMER, and LICENSE ------------- **

Copyright (c) 2026 Andrew Paterson

This file is part of The Codaphela Project: Codaphela LogiCim

Codaphela LogiCim is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Codaphela LogiCim is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Codaphela LogiCim.  If not, see <http://www.gnu.org/licenses/>.

** ------------------------------------------------------------------------ **/
#ifndef __LOGICIM_FAULTS_H__
#define __LOGICIM_FAULTS_H__
#include "BaseLib/Chars.h"
#include "BaseLib/ArrayChars.h"
#include "StandardLib/Pointer.h"
#include "KicadImporterLib/KicadSchemDesign.h"
#include "KicadImporterLib/KicadSchemFaults.h"


class CCircuitFonts;
class CCircuitSignalFaults;
class CCircuitViews;
class CFamilyVoltageConfigurationStore;


//The list of what tests found at pins their schematics don't have (see AddKicadSchemSignalFaults).
#define LOGICIM_UNPLACED_FAULTS	"Found at a pin that isn't in the schematic"
#define LOGICIM_UNCHECKED_TIMES	"Timing that couldn't be checked"
#define LOGICIM_POWER_UP_DATA	"Data that a reset leaves as it powered up"
#define LOGICIM_STILL_CHIPS		"Boards with chips that never switched, so weren't checked"


//The faults in the wiring of the project's schematics (see CheckKicadSchematics), and those of its circuits' signals that
//their tests find (see CCircuitSignalFaults), as they were when last checked.  The schematics are read from KiCad each
//time, not from the circuits, so what's told of the wiring is what's in KiCad now.  The tests are those of the files the
//circuits are in, as they were last saved.  The marks on the faults are the LogiCim files' (see CFaultMarks).
class CLogicimFaults
{
protected:
	CKicadSchemFaults	mcFaults;
	CArrayChars			maszNotRead;  //The schematics that couldn't be.
	CArrayChars			maszUnplaced;  //What a test found at a pin that isn't in the schematic.
	CArrayChars			maszUnchecked;  //What the tests couldn't tell of.
	CArrayChars			maszPowerUpData;  //Whose data a reset leaves as it powered up.
	CArrayChars			maszStillChips;
	uint64				muiMarks;  //A hash of the marks that the faults have.

public:
	void				Init(void);
	void				Kill(void);

	void				Clear(void);
	bool				Check(CCircuitViews* pcCircuits, const char* szProject, CFamilyVoltageConfigurationStore* pcFamilies, Ptr<CCircuitFonts> pFonts);
	bool				CheckFolder(const char* szFolder, CFamilyVoltageConfigurationStore* pcFamilies, Ptr<CCircuitFonts> pFonts, CChars* pszReport);
	bool				FollowMarks(CCircuitViews* pcCircuits);
	CKicadSchemFaults*	GetFaults(void);
	CArrayChars*		GetUnplaced(void);
	CArrayChars*		GetUnchecked(void);
	CArrayChars*		GetPowerUpData(void);
	CArrayChars*		GetStillChips(void);

protected:
	uint64				HashMarks(CCircuitViews* pcCircuits);
	void				CheckSchematics(CArrayChars* paszSchematics, CArrayKicadSchemMachine* pasMachines, CCircuitSignalFaults* pcSignals, CFamilyVoltageConfigurationStore* pcFamilies);
};


#endif // __LOGICIM_FAULTS_H__

