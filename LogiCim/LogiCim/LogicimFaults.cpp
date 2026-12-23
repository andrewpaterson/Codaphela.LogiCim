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
#include "KicadLib/KicadPathVariables.h"
#include "KicadLib/KicadSymbolLibraries.h"
#include "KicadImporterLib/KicadSchemBoardFiles.h"
#include "KicadImporterLib/KicadSchemCheck.h"
#include "KicadImporterLib/KicadSchemDesign.h"
#include "KicadImporterLib/KicadSchemFaultFinder.h"
#include "LogicimFaults.h"


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicimFaults::Init(void)
{
	mcFaults.Init();
	maszNotRead.Init();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicimFaults::Kill(void)
{
	maszNotRead.Kill();
	mcFaults.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicimFaults::Clear(void)
{
	Kill();
	Init();
}


//////////////////////////////////////////////////////////////////////////
//
// Checks the schematics the project's circuits were converted from, plugged
// together if it's a machine.  szProject is its file.  False if there are
// none.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimFaults::Check(CCircuitViews* pcCircuits, const char* szProject, CFamilyVoltageConfigurationStore* pcFamilies)
{
	CArrayChars				aszSchematics;
	CArrayKicadSchemMachine	asMachines;
	bool					bAny;

	aszSchematics.Init();
	asMachines.Init();
	GetProjectSchematics(pcCircuits, &aszSchematics);
	GetProjectMachine(pcCircuits, szProject, &asMachines);
	bAny = aszSchematics.NumElements() > 0;
	CheckSchematics(&aszSchematics, &asMachines, pcFamilies);
	aszSchematics.Kill();
	return bAny;
}


//////////////////////////////////////////////////////////////////////////
//
// Checks the schematics and machines of the LogiCim files under the folder,
// and appends the faults to pszReport as a text file has them.  False if
// there are none.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimFaults::CheckFolder(const char* szFolder, CFamilyVoltageConfigurationStore* pcFamilies, CChars* pszReport)
{
	CArrayChars				aszSchematics;
	CArrayKicadSchemMachine	asMachines;
	bool					bAny;

	aszSchematics.Init();
	asMachines.Init();
	FindFolderSchematics(szFolder, &aszSchematics, &asMachines);
	bAny = aszSchematics.NumElements() > 0;
	CheckSchematics(&aszSchematics, &asMachines, pcFamilies);
	aszSchematics.Kill();
	mcFaults.GetReport(pszReport);
	AppendKicadSchemList(pszReport, "Schematics that couldn't be read", &maszNotRead, MAX_SIZE);
	return bAny;
}


//////////////////////////////////////////////////////////////////////////
//
// Checks the schematics and the machines, which are killed.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimFaults::CheckSchematics(CArrayChars* paszSchematics, CArrayKicadSchemMachine* pasMachines, CFamilyVoltageConfigurationStore* pcFamilies)
{
	CKicadPathVariables		cVariables;
	CKicadSymbolLibraries	cLibraries;
	CKicadSchemReads		cReads;
	size					i;

	Clear();
	cVariables.Init();
	cVariables.LoadKicadCommon();
	cLibraries.Init(&cVariables);
	cLibraries.LoadGlobalTable();
	cReads.Init(&cVariables, &cLibraries);
	CheckKicadSchematics(paszSchematics, pasMachines, &cReads, pcFamilies, &mcFaults, &maszNotRead);
	cReads.Kill();
	for (i = 0; i < pasMachines->NumElements(); i++)
	{
		pasMachines->Get(i)->Kill();
	}
	pasMachines->Kill();
	cLibraries.Kill();
	cVariables.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
CKicadSchemFaults* CLogicimFaults::GetFaults(void) { return &mcFaults; }

