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
#include "KicadImporterLib/KicadSchemDesign.h"
#include "KicadImporterLib/KicadSchemFaults.h"


class CCircuitViews;
class CFamilyVoltageConfigurationStore;


//The faults in the wiring of the project's schematics (see CheckKicadSchematics), as they were when last checked.  The
//schematics are read from KiCad each time, not from the circuits, so what's told is what's in KiCad now.  The marks on
//them are the LogiCim files' (see CFaultMarks).
class CLogicimFaults
{
protected:
	CKicadSchemFaults	mcFaults;
	CArrayChars			maszNotRead;  //The schematics that couldn't be.
	uint64				muiMarks;  //A hash of the marks that the faults have.

public:
	void				Init(void);
	void				Kill(void);

	void				Clear(void);
	bool				Check(CCircuitViews* pcCircuits, const char* szProject, CFamilyVoltageConfigurationStore* pcFamilies);
	bool				CheckFolder(const char* szFolder, CFamilyVoltageConfigurationStore* pcFamilies, CChars* pszReport);
	bool				FollowMarks(CCircuitViews* pcCircuits);
	CKicadSchemFaults*	GetFaults(void);

protected:
	uint64				HashMarks(CCircuitViews* pcCircuits);
	void				CheckSchematics(CArrayChars* paszSchematics, CArrayKicadSchemMachine* pasMachines, CFamilyVoltageConfigurationStore* pcFamilies);
};


#endif // __LOGICIM_FAULTS_H__

