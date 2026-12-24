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
#include "BaseLib/ConstructorCall.h"
#include "BaseLib/FileUtil.h"
#include "BaseLib/StringHelper.h"
#include "StandardLib/ClassDefines.h"
#include "StandardLib/Objects.h"
#include "CircuitFile.h"
#include "CircuitFonts.h"
#include "CircuitTestRun.h"
#include "CircuitPowerUps.h"
#include "CircuitTestFiles.h"


//What a file with a test in it has.
#define CIRCUIT_TEST_ELEMENT	"<Test name="


//////////////////////////////////////////////////////////////////////////
//
// The files under the folder, and in the folders in it.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitTestFiles::Init(const char* szFolder, CFamilyVoltageConfigurationStore* pcFamilies, Ptr<CCircuitFonts> pFonts)
{
	CArrayChars	aszFiles;
	CFileUtil	cFileUtil;
	CChars		szFullPath;

	GetFullPath(&szFullPath, szFolder);
	aszFiles.Init();
	cFileUtil.FindFilesWithExtension(szFullPath.Text(), "xml", &aszFiles, true, false);
	aszFiles.QuickSort();
	Init(&aszFiles, pcFamilies, pFonts);
	mszFolder.Set(szFullPath.Text());
	aszFiles.Kill();
	szFullPath.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Those of the files that have a test.  The families outlive it.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitTestFiles::Init(CArrayChars* paszFiles, CFamilyVoltageConfigurationStore* pcFamilies, Ptr<CCircuitFonts> pFonts)
{
	size	i;

	PreInit();

	mpcFamilies = pcFamilies;
	mpFonts = pFonts;
	mpEditor = NULL;
	mszFolder.Init();
	maszFiles.Init();
	muiFile = 0;
	muiTest = 0;
	mszFailed.Init();
	mszNotRun.Init();
	mszPassed.Init();
	muiFailed = 0;
	muiNotRun = 0;
	muiPassed = 0;
	mcSignalFaults.Init();
	mbPowerUps = false;
	for (i = 0; i < paszFiles->NumElements(); i++)
	{
		if (IsTextInFile(paszFiles->GetText(i), CIRCUIT_TEST_ELEMENT))
		{
			maszFiles.Add(paszFiles->GetText(i));
		}
	}

	PostInit();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CCircuitTestFiles::Class(void)
{
	Transient();  //Work in progress: never saved.
	U_Pointer(mpcFamilies);
	M_Pointer(mpFonts);
	M_Pointer(mpEditor);
	U_Unknown(CChars, mszFolder);
	U_Unknown(CArrayChars, maszFiles);
	U_Size(muiFile);
	U_Size(muiTest);
	U_Unknown(CChars, mszFailed);
	U_Unknown(CChars, mszNotRun);
	U_Unknown(CChars, mszPassed);
	U_Size(muiFailed);
	U_Size(muiNotRun);
	U_Size(muiPassed);
	U_Unknown(CCircuitSignalFaults, mcSignalFaults);
	U_Bool(mbPowerUps);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CCircuitTestFiles::Free(void)
{
	mcSignalFaults.Kill();
	mszPassed.Kill();
	mszNotRun.Kill();
	mszFailed.Kill();
	maszFiles.Kill();
	mszFolder.Kill();
	mpcFamilies = NULL;
}


void CCircuitTestFiles::CheckPowerUps(void) { mbPowerUps = true; }
size CCircuitTestFiles::NumFiles(void) const { return maszFiles.NumElements(); }
size CCircuitTestFiles::NumFailed(void) const { return muiFailed; }
size CCircuitTestFiles::NumPassed(void) const { return muiPassed; }
size CCircuitTestFiles::NumNotRun(void) const { return muiNotRun; }
CCircuitSignalFaults* CCircuitTestFiles::GetSignalFaults(void) { return &mcSignalFaults; }


//////////////////////////////////////////////////////////////////////////
//
// The test being run, or about to be, NULL if the file has no more.
//
//////////////////////////////////////////////////////////////////////////
SCircuitTest* CCircuitTestFiles::GetTest(void)
{
	CCircuitTests*	pcTests;

	pcTests = &mpEditor->GetCircuits()->GetOwnFile()->cTests;
	return (muiTest < pcTests->NumTests()) ? pcTests->GetTest(muiTest) : NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// The next file, in an editor of its own.
//
//////////////////////////////////////////////////////////////////////////
bool CCircuitTestFiles::OpenFile(void)
{
	OTMallocHeld<CCircuitEditor>(mpEditor, mpcFamilies, mpFonts);
	muiTest = 0;
	if (!mpEditor->Load(maszFiles.GetText(muiFile)))
	{
		mpEditor = NULL;
		return false;
	}
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// Runs the test in hand on by so many of its simulation's times, or begins
// the next.  True while there's more to do.
//
//////////////////////////////////////////////////////////////////////////
bool CCircuitTestFiles::Step(size uiEvents)
{
	CCircuitTestRun*	pcRun;
	CChars				szWhy;

	if (muiFile >= maszFiles.NumElements())
	{
		return false;
	}
	if (mpEditor.IsNull() && !OpenFile())
	{
		AddNotRun(NULL, "the file couldn't be read.");
		muiFile++;
		return muiFile < maszFiles.NumElements();
	}
	if (GetTest() == NULL)
	{
		mpEditor = NULL;
		muiFile++;
		return muiFile < maszFiles.NumElements();
	}

	pcRun = mpEditor->GetTestRun();
	if (pcRun == NULL)
	{
		if (!mpEditor->StartTest(mpEditor->GetCircuits()->GetOwnFile(), GetTest()->szName.Text()))
		{
			szWhy.Init("there is no circuit ");
			szWhy.Append(GetTest()->szCircuit.Text());
			szWhy.Append(".");
			AddNotRun(GetTest()->szName.Text(), szWhy.Text());
			szWhy.Kill();
			muiTest++;
			return true;
		}
		pcRun = mpEditor->GetTestRun();
		pcRun->RunTo(MAX_SIZE);
	}
	if (!pcRun->Step(uiEvents))
	{
		AddResult(pcRun);
		mpEditor->EndTest();
		CheckTestPowerUps();
		muiTest++;
	}
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CCircuitTestFiles::RunAll(void)
{
	while (Step(MAX_SIZE))
	{
	}
}


//////////////////////////////////////////////////////////////////////////
//
// What the reset in the test that has just run leaves as it powered up, of a
// circuit converted from a schematic.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitTestFiles::CheckTestPowerUps(void)
{
	CCircuitPowerUps	cPowerUps;
	SProjectFile*		psFile;

	psFile = mpEditor->GetCircuits()->GetOwnFile();
	if (mbPowerUps && !psFile->sSource.IsEmpty())
	{
		cPowerUps.Init();
		cPowerUps.Check(&mpEditor, psFile, GetTest(), &mcSignalFaults);
		cPowerUps.Kill();
	}
}


//////////////////////////////////////////////////////////////////////////
//
// How many of the files are done with, and what is being run now appended
// to pszDoing.
//
//////////////////////////////////////////////////////////////////////////
size CCircuitTestFiles::GetDone(CChars* pszDoing)
{
	if (muiFile < maszFiles.NumElements())
	{
		AppendTestName(pszDoing, (mpEditor.IsNotNull() && (GetTest() != NULL)) ? GetTest()->szName.Text() : NULL);
	}
	return muiFile;
}


//////////////////////////////////////////////////////////////////////////
//
// The file in hand from the folder on, and the test: "Audio/Audio
// Clock.xml: Divides by 3".
//
//////////////////////////////////////////////////////////////////////////
void CCircuitTestFiles::AppendTestName(CChars* pszDest, const char* szTest)
{
	CFileUtil	cFileUtil;
	CChars		szFile;

	szFile.Init(maszFiles.GetText(muiFile));
	cFileUtil.RelativePath(&szFile, mszFolder.Text());
	pszDest->Append(szFile.Text());
	szFile.Kill();
	if (szTest != NULL)
	{
		pszDest->AppendList(": ", szTest, NULL);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// szWhy can be several lines.  With no test it's the whole file.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitTestFiles::AddNotRun(const char* szTest, const char* szWhy)
{
	CArrayChars	aszLines;
	size		i;

	AppendTestName(&mszNotRun, szTest);
	mszNotRun.Append("\n");
	aszLines.Init();
	aszLines.Split(szWhy, '\n');
	for (i = 0; i < aszLines.NumElements(); i++)
	{
		mszNotRun.AppendList("    ", aszLines.GetText(i), "\n", NULL);
	}
	aszLines.Kill();
	muiNotRun++;
}


//////////////////////////////////////////////////////////////////////////
//
// A test that has run: each row that failed, with its note and what was
// wrong.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitTestFiles::AddResult(CCircuitTestRun* pcRun)
{
	SCircuitTest*	psTest;
	SCircuitSource*	psSource;
	const char*		szNote;
	size			i;

	psTest = pcRun->GetTest();
	if (!pcRun->CanRun())
	{
		AddNotRun(psTest->szName.Text(), pcRun->GetError());
		return;
	}
	psSource = &mpEditor->GetCircuits()->GetOwnFile()->sSource;
	mcSignalFaults.Add(pcRun, psSource->IsEmpty() ? maszFiles.GetText(muiFile) : psSource->szSchematic.Text());
	if (pcRun->GetResult() != CTRS_Failed)
	{
		AppendTestName(&mszPassed, psTest->szName.Text());
		mszPassed.Append("\n");
		muiPassed++;
		return;
	}
	AppendTestName(&mszFailed, psTest->szName.Text());
	mszFailed.Append("\n");
	muiFailed++;
	for (i = 0; i < pcRun->NumRowsRun(); i++)
	{
		if (pcRun->GetResult(i)->eResult == CTRS_Failed)
		{
			szNote = psTest->asRows.Get(i)->szNote.Text();
			mszFailed.Append("    Row ");
			mszFailed.Append(i + 1);
			mszFailed.AppendList(StrEmpty(szNote) ? "" : ", ", szNote, ": ", NULL);
			pcRun->AppendWrong(&mszFailed, i);
			mszFailed.Append("\n");
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// "Tests: 12 passed, 3 failed, 1 couldn't be run."
//
//////////////////////////////////////////////////////////////////////////
void CCircuitTestFiles::AppendCounts(CChars* pszDest)
{
	pszDest->Append("Tests: ");
	pszDest->Append(muiPassed);
	pszDest->Append(" passed, ");
	pszDest->Append(muiFailed);
	pszDest->Append(" failed");
	if (muiNotRun > 0)
	{
		pszDest->Append(", ");
		pszDest->Append(muiNotRun);
		pszDest->Append(" couldn't be run");
	}
	pszDest->Append(".");
}


//////////////////////////////////////////////////////////////////////////
//
// The counts, then each test by how it went, those that failed first.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitTestFiles::AppendReport(CChars* pszDest)
{
	AppendCounts(pszDest);
	pszDest->Append("\n");
	pszDest->AppendList(mszFailed.Empty() ? "" : "\nFailed\n", mszFailed.Text(), NULL);
	pszDest->AppendList(mszNotRun.Empty() ? "" : "\nCouldn't be run\n", mszNotRun.Text(), NULL);
	pszDest->AppendList(mszPassed.Empty() ? "" : "\nPassed\n", mszPassed.Text(), NULL);
}
