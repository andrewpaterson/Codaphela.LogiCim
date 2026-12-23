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
#include "BaseLib/FileUtil.h"
#include "CircuitEditorInternal.h"


//////////////////////////////////////////////////////////////////////////
//
// Writes the project's file, and first each included file whose circuits
// aren't as it has them.  One that something else has written since it was
// read is only written with bOverwrite; without, it's left, and the
// project saved without it (GetChangedFiles says which these are).  An
// edit in progress is discarded first, so what's saved is what's
// simulated.  False if a file can't be written, when those after it
// aren't, or if szFilename is an included file.
//
//////////////////////////////////////////////////////////////////////////
bool CCircuitEditor::Save(const char* szFilename, bool bOverwrite)
{
	CXMLWriter				cWriter;
	CChars					szPath;
	CArrayProjectFilePtr	apsChanged;
	CArrayProjectFilePtr	apsOnDisk;
	SProjectFile*			psFile;
	SWrittenFile*			psWritten;
	CFileUtil				cFileUtil;
	size					i;
	bool					bResult;

	DiscardEdit();

	GetFullPath(&szPath, szFilename);
	bResult = (mpcCircuits->FindFile(szPath.Text()) == NULL);
	szPath.Kill();
	if (!bResult)
	{
		return gcLogger.Error2(__METHOD__, " The project includes [", szFilename, "], so it can't be saved in it.", NULL);
	}

	apsChanged.Init();
	apsOnDisk.Init();
	GetChangedFiles(&apsChanged, &apsOnDisk);
	for (i = 0; (i < apsChanged.NumElements()) && bResult; i++)
	{
		psFile = apsChanged.GetPtr(i);
		if (bOverwrite || (apsOnDisk.Find(psFile) == ARRAY_ELEMENT_NOT_FOUND))
		{
			bResult = SaveProjectFile(mpcCircuits, psFile);
			if (bResult)
			{
				psWritten = masWritten.Add();
				psWritten->uiContents = psFile->uiContents;
				psWritten->uiCircuits = psFile->uiCircuits;
			}
		}
	}
	apsOnDisk.Kill();
	apsChanged.Kill();
	if (!bResult)
	{
		return false;
	}

	cWriter.Init();
	SaveXML(&cWriter, szFilename);
	cFileUtil.TouchDir(szFilename, true);
	bResult = cWriter.Write(szFilename);
	cWriter.Kill();
	if (!bResult)
	{
		return gcLogger.Error2(__METHOD__, " Could not write [", szFilename, "].", NULL);
	}
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// The included files whose circuits aren't as the files have them, into
// initialised arrays: all of them, and those of them that something else
// has written since they were read or saved.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitEditor::GetChangedFiles(CArrayProjectFilePtr* papsChanged, CArrayProjectFilePtr* papsOnDisk)
{
	size			i;
	SProjectFile*	psFile;
	bool			bOnDisk;

	for (i = 1; i < mpcCircuits->NumFiles(); i++)
	{
		psFile = mpcCircuits->GetFile(i);
		if (IsFileChanged(psFile, &bOnDisk))
		{
			papsChanged->Add(psFile);
			if (bOnDisk)
			{
				papsOnDisk->Add(psFile);
			}
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Whether the included file's circuits must be written for it to have them
// as they are.  What the file holds is known if it's as it was read, or
// as Save wrote it, which undoing past the save still has the older hashes
// of.  Otherwise something else wrote it (*pbOnDisk), and they're changed
// if they are as neither.
//
//////////////////////////////////////////////////////////////////////////
bool CCircuitEditor::IsFileChanged(SProjectFile* psFile, bool* pbOnDisk)
{
	uint64	uiContents;
	uint64	uiCircuits;
	size	i;
	bool	bChanged;

	*pbOnDisk = false;
	if (psFile->bMissing)
	{
		return false;
	}
	uiContents = HashFileContents(psFile->szPath.Text());
	uiCircuits = mpcCircuits->HashFileCircuits(psFile);
	if (uiContents == psFile->uiContents)
	{
		return uiCircuits != psFile->uiCircuits;
	}
	bChanged = (uiCircuits != psFile->uiCircuits);
	for (i = 0; i < masWritten.NumElements(); i++)
	{
		if (masWritten.Get(i)->uiContents == uiContents)
		{
			return uiCircuits != masWritten.Get(i)->uiCircuits;
		}
		bChanged &= (uiCircuits != masWritten.Get(i)->uiCircuits);
	}
	*pbOnDisk = bChanged;
	return bChanged;
}


//////////////////////////////////////////////////////////////////////////
//
// Includes the file in the file of the circuit edited, a change undo takes
// back, so its main circuit, which this returns, can be placed.
// szProjectFilename is the project's own, empty if it has none.  NULL,
// with why in the circuits' messages, if it can't be included (see
// CCircuitViews::Include).
//
//////////////////////////////////////////////////////////////////////////
CCircuitView* CCircuitEditor::IncludeFile(const char* szFilename, const char* szProjectFilename)
{
	SProjectFile*	psFile;

	DiscardEdit();
	psFile = mpcCircuits->Include(szFilename, (mpcCircuit != NULL) ? mpcCircuit->GetFile() : mpcCircuits->GetOwnFile(), szProjectFilename);
	if (psFile == NULL)
	{
		return NULL;
	}
	LayOutChangedInstances(mpcCircuits);
	PushUndo(false);
	return mpcCircuits->GetMain(psFile);
}


//////////////////////////////////////////////////////////////////////////
//
// Takes the included file of the key's circuit out of the project, with
// every instance of it in the project's own circuits: a change undo takes
// back.  Wires that went to them stay.  It stays as a file that others in
// the project include, if one does.  If what's edited is in it, the circuit
// simulated, or then the project's main one, is edited instead.  The file
// itself isn't touched.  False if the project doesn't include it itself
// (CCircuitViews::CanRemoveInclude).
//
//////////////////////////////////////////////////////////////////////////
bool CCircuitEditor::RemoveInclude(const char* szKey)
{
	CCircuitView*			pcCircuit;
	CCircuitView*			pcEdited;
	SProjectFile*			psFile;
	CArrayProjectFilePtr	apsUnused;
	CArrayComponentViewPtr	apcInstances;
	CArrayTraceViewPtr		apcNoTraces;
	size					i;
	size					j;

	pcCircuit = mpcCircuits->Get(szKey);
	if ((pcCircuit == NULL) || !mpcCircuits->CanRemoveInclude(pcCircuit->GetFile()))
	{
		return false;
	}
	DiscardEdit();
	LeaveInstances();
	psFile = pcCircuit->GetFile();
	pcEdited = mpcCircuit;
	apcNoTraces.Init();
	for (i = 0; i < mpcCircuits->NumCircuits(); i++)
	{
		mpcCircuit = mpcCircuits->Get(i);
		apcInstances.Init();
		for (j = 0; mpcCircuit->GetFile()->IsOwn() && (j < mpcCircuit->NumComponents()); j++)
		{
			if ((mpcCircuit->GetComponent(j)->GetCircuitInstanceView() != NULL) && (mpcCircuit->GetComponent(j)->GetCircuitInstanceView()->GetInstanceCircuitView()->GetFile() == psFile))
			{
				apcInstances.Add(mpcCircuit->GetComponent(j));
			}
		}
		if (apcInstances.NumElements() > 0)
		{
			DeleteViews(&apcInstances, &apcNoTraces);
		}
		apcInstances.Kill();
	}
	apcNoTraces.Kill();
	mpcCircuit = pcEdited;

	apsUnused.Init();
	mpcCircuits->RemoveInclude(psFile, &apsUnused);
	if (apsUnused.Find(GetTopCircuit()->GetFile()) != ARRAY_ELEMENT_NOT_FOUND)
	{
		Simulate(mpcCircuits->GetMain(mpcCircuits->GetOwnFile())->GetTypeName());
	}
	for (i = 0; i < apsUnused.NumElements(); i++)
	{
		mpcCircuits->RemoveFile(apsUnused.GetPtr(i));
	}
	apsUnused.Kill();
	UpdateHover();
	PushUndo(false);
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// Moves the circuit to a file of its own with those it uses (see
// CCircuitViews::MoveToFile), which Save will write: a change undo takes
// back.  The project is loaded again with it moved, as an undo is, its
// simulation going on.  NULL if it can't be, which CCircuitViews::
// CanMoveToFile says beforehand.
//
//////////////////////////////////////////////////////////////////////////
CCircuitView* CCircuitEditor::MoveCircuitToFile(const char* szKey, const char* szFilename)
{
	CXMLWriter		cWriter;
	CMarkup			cMarkup;
	CMarkupTag*		pcRoot;
	CChars			szPath;
	CArrayChars		aszKeys;
	const char*		szFollowed;
	size			i;
	bool			bResult;

	DiscardEdit();
	aszKeys.Init();
	mpcCircuits->GetKeys(&aszKeys);
	cWriter.Init();
	SaveXML(&cWriter);
	cMarkup.Init();
	pcRoot = ReadCircuitTextRoot(&cMarkup, cWriter.GetText(), "the project", "Circuits");
	bResult = aszKeys.Contains(szKey) && (pcRoot != NULL) && LoadProjectXML(pcRoot, NULL, szKey, szFilename);
	cMarkup.Kill();
	cWriter.Kill();
	if (!bResult)
	{
		aszKeys.Kill();
		return NULL;
	}
	for (i = 0; i < masTabs.NumElements(); i++)
	{
		szFollowed = mpcCircuits->FollowKey(&aszKeys, masTabs.Get(i)->szCircuit.Text());
		if (szFollowed != NULL)
		{
			masTabs.Get(i)->szCircuit.Set(szFollowed);
		}
	}
	aszKeys.Kill();
	PushUndo(false);
	GetFullPath(&szPath, szFilename);
	i = mpcCircuits->NumFiles() - 1;
	while (!IsSamePath(mpcCircuits->GetFile(i)->szPath.Text(), szPath.Text()))
	{
		i--;
	}
	szPath.Kill();
	return mpcCircuits->GetMain(mpcCircuits->GetFile(i));
}


//////////////////////////////////////////////////////////////////////////
//
// Marks a fault of the file, or with FM_None takes its mark away (see
// CFaultMarks::Set): a change undo takes back, and Save writes the file.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitEditor::SetFaultMark(SProjectFile* psFile, SFaultMark* psMark)
{
	DiscardEdit();
	psFile->cMarks.Set(psMark);
	PushUndo(false);
}


//////////////////////////////////////////////////////////////////////////
//
// Puts a copy of the test in the file, in place of the one of its name: a
// change undo takes back, and Save writes the file.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitEditor::SetTest(SProjectFile* psFile, SCircuitTest* psTest)
{
	DiscardEdit();
	psFile->cTests.Set(psTest);
	PushUndo(false);
}


//////////////////////////////////////////////////////////////////////////
//
// A change, if the file has a test of the name.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitEditor::RemoveTest(SProjectFile* psFile, const char* szName)
{
	DiscardEdit();
	if (psFile->cTests.Remove(szName))
	{
		PushUndo(false);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Puts the files of papsConverted, whose circuits are pcConverted's, in
// place of the project's of the same paths, and in it if it hasn't them
// (see CCircuitViews::SaveReplacedXML): a change undo takes back, which
// Save will write.  The simulation starts afresh and nothing is selected.
// False if they can't be, with the project as it was.
//
//////////////////////////////////////////////////////////////////////////
bool CCircuitEditor::ReplaceFiles(CCircuitViews* pcConverted, CArrayProjectFilePtr* papsConverted, const char* szProjectFilename)
{
	CXMLWriter	cWriter;
	CMarkup		cMarkup;
	CMarkupTag*	pcRoot;
	bool		bResult;

	DiscardEdit();
	cWriter.Init();
	cWriter.Begin("Logicim");
	cWriter.Attribute("version", (int32)CIRCUIT_FILE_VERSION);
	SaveEditorXML(&cWriter, NULL);
	mpcCircuits->SaveReplacedXML(&cWriter, pcConverted, papsConverted, szProjectFilename);
	cWriter.End();
	cMarkup.Init();
	pcRoot = ReadCircuitTextRoot(&cMarkup, cWriter.GetText(), "the files converted", "Circuits");
	bResult = (pcRoot != NULL) && LoadProjectXML(pcRoot, NULL, NULL, NULL);
	cMarkup.Kill();
	cWriter.Kill();
	if (bResult)
	{
		PushUndo(false);
	}
	return bResult;
}


//////////////////////////////////////////////////////////////////////////
//
// The circuit of the key as attributes: its type name, circuit, and if it's
// an included file's, file, relative to szFilename's folder or in full if
// that's NULL.  A circuit the project hasn't any more is written by its
// key.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitEditor::SaveCircuitKeyXML(CXMLWriter* pcWriter, const char* szKey, const char* szFilename)
{
	CCircuitView*	pcCircuit;
	CChars			szFile;
	CChars			szDirectory;

	pcCircuit = mpcCircuits->Get(szKey);
	pcWriter->Attribute("circuit", (pcCircuit != NULL) ? pcCircuit->GetTypeName() : szKey);
	if ((pcCircuit != NULL) && !pcCircuit->GetFile()->IsOwn())
	{
		szFile.Init(pcCircuit->GetFile()->szPath);
		if (szFilename != NULL)
		{
			GetFileDirectory(&szDirectory, szFilename);
			ChangeFilePath(&szFile, szDirectory.Text(), true);
			szDirectory.Kill();
		}
		pcWriter->Attribute("file", szFile.Text());
		szFile.Kill();
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The instances in pcCircuits, just loaded, whose subcircuits have changed
// since they were laid out (CCircuitViews::GetInstancesOutOfDate), laid out
// again with their wires routed to where their pins are now, circuit by
// circuit (LayOutInstancesIn).  Without fonts they keep their boxes.  A
// file converted from a schematic that hasn't been edited still hasn't
// (CCircuitViews::IsEdited).  False if there are none.
//
//////////////////////////////////////////////////////////////////////////
bool CCircuitEditor::LayOutChangedInstances(CCircuitViews* pcCircuits)
{
	size					i;
	CArrayComponentViewPtr	apcInstances;
	CCircuitViews*			pcProject;
	CArrayProjectFilePtr	apsUnedited;
	SProjectFile*			psFile;
	bool					bAny;

	bAny = false;
	apsUnedited.Init();
	for (i = 0; i < pcCircuits->NumCircuits(); i++)
	{
		psFile = pcCircuits->Get(i)->GetFile();
		apcInstances.Init();
		pcCircuits->GetInstancesOutOfDate(pcCircuits->Get(i), &apcInstances);
		if (!apcInstances.IsEmpty() && (apsUnedited.Find(psFile) == ARRAY_ELEMENT_NOT_FOUND) && !pcCircuits->IsEdited(psFile))
		{
			apsUnedited.Add(psFile);
		}
		apcInstances.Kill();
	}
	for (i = 0; i < pcCircuits->NumCircuits(); i++)
	{
		apcInstances.Init();
		pcCircuits->GetInstancesOutOfDate(pcCircuits->Get(i), &apcInstances);
		if (apcInstances.NumElements() > 0)
		{
			if (!bAny)
			{
				DiscardEdit();
				bAny = true;
			}
			pcProject = mpcCircuits;
			mpcCircuits = pcCircuits;
			LayOutInstancesIn(pcCircuits->Get(i), &apcInstances);
			mpcCircuits = pcProject;
		}
		apcInstances.Kill();
	}
	for (i = 0; i < apsUnedited.NumElements(); i++)
	{
		pcCircuits->SetConverted(apsUnedited.GetPtr(i));
	}
	apsUnedited.Kill();
	return bAny;
}
