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
#include "BaseLib/ArrayRecords.h"
#include "BaseLib/FNVHash.h"
#include "BaseLib/XMLWriter.h"
#include "KicadLib/KicadPathVariables.h"
#include "KicadLib/KicadSymbolLibraries.h"
#include "KicadImporterLib/KicadSchemBoardFiles.h"
#include "KicadImporterLib/KicadSchemCheck.h"
#include "KicadImporterLib/KicadSchemDesign.h"
#include "KicadImporterLib/KicadSchemFaultFinder.h"
#include "KicadImporterLib/KicadSchemSignalCheck.h"
#include "LogicimLib/CircuitTestFiles.h"
#include "LogicimLib/CircuitViews.h"
#include "LogicimFaults.h"


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicimFaults::Init(void)
{
	mcFaults.Init();
	muiMarks = 0;
	maszNotRead.Init();
	maszUnplaced.Init();
	maszUnchecked.Init();
	maszPowerUpData.Init();
	maszStillChips.Init();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicimFaults::Kill(void)
{
	maszStillChips.Kill();
	maszPowerUpData.Kill();
	maszUnchecked.Kill();
	maszUnplaced.Kill();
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
// together if it's a machine, and runs the tests of its files, szProject and
// those it includes.  False if there are no schematics.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimFaults::Check(CCircuitViews* pcCircuits, const char* szProject, CFamilyVoltageConfigurationStore* pcFamilies, Ptr<CCircuitFonts> pFonts)
{
	Ptr<CCircuitTestFiles>	pTests;
	CArrayChars				aszFiles;
	CArrayChars				aszSchematics;
	CArrayKicadSchemMachine	asMachines;
	bool					bAny;
	size					i;

	aszFiles.Init();
	for (i = 0; i < pcCircuits->NumFiles(); i++)
	{
		aszFiles.Add(pcCircuits->GetFile(i)->IsOwn() ? szProject : pcCircuits->GetFile(i)->szPath.Text());
	}
	pTests = OTMalloc<CCircuitTestFiles>(&aszFiles, pcFamilies, pFonts);
	aszFiles.Kill();
	pTests->CheckPowerUps();
	pTests->RunAll();
	aszSchematics.Init();
	asMachines.Init();
	GetProjectSchematics(pcCircuits, &aszSchematics);
	GetProjectMachine(pcCircuits, szProject, &asMachines);
	bAny = aszSchematics.NumElements() > 0;
	CheckSchematics(&aszSchematics, &asMachines, pTests->GetSignalFaults(), pcFamilies);
	aszSchematics.Kill();
	FollowMarks(pcCircuits);
	return bAny;
}


//////////////////////////////////////////////////////////////////////////
//
// Checks the schematics and machines of the LogiCim files under the folder,
// runs their tests, and appends the faults to pszReport as a text file has them.  False if
// there are none.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimFaults::CheckFolder(const char* szFolder, CFamilyVoltageConfigurationStore* pcFamilies, Ptr<CCircuitFonts> pFonts, CChars* pszReport)
{
	Ptr<CCircuitTestFiles>	pTests;
	CArrayChars				aszSchematics;
	CArrayKicadSchemMachine	asMachines;
	CArrayKicadSchemMarks	asMarks;
	bool					bAny;
	size					i;

	aszSchematics.Init();
	asMachines.Init();
	asMarks.Init();
	pTests = OTMalloc<CCircuitTestFiles>(szFolder, pcFamilies, pFonts);
	pTests->CheckPowerUps();
	pTests->RunAll();
	FindFolderSchematics(szFolder, &aszSchematics, &asMachines, &asMarks);
	bAny = aszSchematics.NumElements() > 0;
	CheckSchematics(&aszSchematics, &asMachines, pTests->GetSignalFaults(), pcFamilies);
	aszSchematics.Kill();
	for (i = 0; i < asMarks.NumElements(); i++)
	{
		mcFaults.SetMarks(asMarks.Get(i)->szSchematic.Text(), &asMarks.Get(i)->cMarks);
	}
	KillRecords(&asMarks);
	mcFaults.Sort();
	mcFaults.GetReport(pszReport);
	AppendKicadSchemList(pszReport, "Schematics that couldn't be read", &maszNotRead, MAX_SIZE);
	AppendKicadSchemList(pszReport, LOGICIM_UNPLACED_FAULTS, &maszUnplaced, MAX_SIZE);
	AppendKicadSchemList(pszReport, LOGICIM_UNCHECKED_TIMES, &maszUnchecked, MAX_SIZE);
	AppendKicadSchemList(pszReport, LOGICIM_POWER_UP_DATA, &maszPowerUpData, MAX_SIZE);
	AppendKicadSchemList(pszReport, LOGICIM_STILL_CHIPS, &maszStillChips, MAX_SIZE);
	if (pTests->NumFiles() > 0)
	{
		pszReport->Append("\n");
		pTests->AppendCounts(pszReport);
		pszReport->Append("\n");
	}
	return bAny;
}


//////////////////////////////////////////////////////////////////////////
//
// The marks on the project's faults are those its files have now.  False if
// they were already.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimFaults::FollowMarks(CCircuitViews* pcCircuits)
{
	SProjectFile*	psFile;
	uint64			uiMarks;
	size			i;

	uiMarks = HashMarks(pcCircuits);
	if (uiMarks == muiMarks)
	{
		return false;
	}
	muiMarks = uiMarks;
	mcFaults.ClearMarks();
	for (i = 0; i < pcCircuits->NumFiles(); i++)
	{
		psFile = pcCircuits->GetFile(i);
		mcFaults.SetMarks(psFile->sSource.szSchematic.Text(), &psFile->cMarks);
	}
	mcFaults.Sort();
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
uint64 CLogicimFaults::HashMarks(CCircuitViews* pcCircuits)
{
	CXMLWriter	cWriter;
	uint64		uiHash;
	size		i;

	cWriter.Init();
	cWriter.Begin("Marks");
	for (i = 0; i < pcCircuits->NumFiles(); i++)
	{
		cWriter.Begin("File");
		pcCircuits->GetFile(i)->cMarks.SaveXML(&cWriter);
		cWriter.End();
	}
	cWriter.End();
	uiHash = FNVHash64(cWriter.GetText(), strlen(cWriter.GetText()));
	cWriter.Kill();
	return uiHash;
}


//////////////////////////////////////////////////////////////////////////
//
// Checks the schematics and the machines, which are killed, and adds the
// faults of the signals that tests found.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimFaults::CheckSchematics(CArrayChars* paszSchematics, CArrayKicadSchemMachine* pasMachines, CCircuitSignalFaults* pcSignals, CFamilyVoltageConfigurationStore* pcFamilies)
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
	AddKicadSchemSignalFaults(pcSignals, pasMachines, &cReads, &mcFaults, &maszUnplaced);
	GetKicadSchemSignalsUnchecked(pcSignals, pasMachines, &maszUnchecked);
	GetKicadSchemPowerUpData(pcSignals, &maszPowerUpData);
	GetKicadSchemStillChips(pcSignals, &maszStillChips);
	mcFaults.Sort();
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
CArrayChars* CLogicimFaults::GetUnplaced(void) { return &maszUnplaced; }
CArrayChars* CLogicimFaults::GetUnchecked(void) { return &maszUnchecked; }
CArrayChars* CLogicimFaults::GetPowerUpData(void) { return &maszPowerUpData; }
CArrayChars* CLogicimFaults::GetStillChips(void) { return &maszStillChips; }

