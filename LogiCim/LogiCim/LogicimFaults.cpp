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
#include "KicadImporterLib/KicadSchemDesign.h"
#include "KicadImporterLib/KicadSchemFaultFinder.h"
#include "KicadImporterLib/KicadSchemSupplyCheck.h"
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
// Checks the schematics the project's circuits were converted from.  False if
// there are none.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimFaults::Check(CCircuitViews* pcCircuits)
{
	CArrayChars	aszSchematics;
	bool		bAny;

	aszSchematics.Init();
	GetProjectSchematics(pcCircuits, &aszSchematics);
	bAny = aszSchematics.NumElements() > 0;
	CheckSchematics(&aszSchematics);
	aszSchematics.Kill();
	return bAny;
}


//////////////////////////////////////////////////////////////////////////
//
// Checks the schematics of the LogiCim files under the folder, and appends the
// faults to pszReport as a text file has them.  False if there are none.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimFaults::CheckFolder(const char* szFolder, CChars* pszReport)
{
	CArrayChars	aszSchematics;
	bool		bAny;

	aszSchematics.Init();
	FindBoardSchematics(szFolder, &aszSchematics);
	bAny = aszSchematics.NumElements() > 0;
	CheckSchematics(&aszSchematics);
	aszSchematics.Kill();
	mcFaults.GetReport(pszReport);
	AppendKicadSchemList(pszReport, "Schematics that couldn't be read", &maszNotRead, MAX_SIZE);
	return bAny;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicimFaults::CheckSchematics(CArrayChars* paszSchematics)
{
	CKicadPathVariables		cVariables;
	CKicadSymbolLibraries	cLibraries;
	CKicadSchemReads		cReads;

	Clear();
	cVariables.Init();
	cVariables.LoadKicadCommon();
	cLibraries.Init(&cVariables);
	cLibraries.LoadGlobalTable();
	cReads.Init(&cVariables, &cLibraries);
	CheckKicadSchematics(paszSchematics, &cReads, &mcFaults, &maszNotRead);
	cReads.Kill();
	cLibraries.Kill();
	cVariables.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
CKicadSchemFaults* CLogicimFaults::GetFaults(void) { return &mcFaults; }

