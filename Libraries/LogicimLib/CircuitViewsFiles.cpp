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
#include <stdlib.h>
#include <string.h>
#include "BaseLib/ConstructorCall.h"
#include "BaseLib/PointerFunctions.h"
#include "BaseLib/Logger.h"
#include "BaseLib/StringHelper.h"
#include "BaseLib/FileUtil.h"
#include "BaseLib/FNVHash.h"
#include "BaseLib/XMLFile.h"
#include "BaseLib/XMLWriter.h"
#include "MicroprocessorLib/StateXMLFields.h"
#include "SubcircuitInstanceView.h"
#include "PlugView.h"
#include "CircuitFile.h"
#include "CircuitViews.h"


//////////////////////////////////////////////////////////////////////////
//
// A message for the user, from its pieces.
//
//////////////////////////////////////////////////////////////////////////
//noinspection NearDuplicate: five pieces appended, as other sentences are.
static void AddMessage(CArrayChars* paszMessages, const char* sz1, const char* sz2, const char* sz3 = "", const char* sz4 = "", const char* sz5 = "")
{
	CChars*	psz;

	psz = paszMessages->Add();
	psz->Append(sz1);
	psz->Append(sz2);
	psz->Append(sz3);
	psz->Append(sz4);
	psz->Append(sz5);
}


//////////////////////////////////////////////////////////////////////////
//
// A file with no circuits yet, after the others.
//
//////////////////////////////////////////////////////////////////////////
SProjectFile* CCircuitViews::AddFile(const char* szFullPath)
{
	SProjectFile*	psFile;

	psFile = NewMalloc<SProjectFile>();
	psFile->Init(szFullPath);
	mapsFiles.Add(psFile);
	return psFile;
}


//////////////////////////////////////////////////////////////////////////
//
// A file for circuits still to be added, which isn't written until the
// project is saved, over whatever is there now.
//
//////////////////////////////////////////////////////////////////////////
SProjectFile* CCircuitViews::AddNewFile(const char* szFilename)
{
	SProjectFile*	psFile;
	CChars			szPath;

	GetFullPath(&szPath, szFilename);
	psFile = AddFile(szPath.Text());
	psFile->uiContents = HashFileContents(szPath.Text());
	szPath.Kill();
	return psFile;
}


size CCircuitViews::NumFiles(void) const { return mapsFiles.NumElements(); }
SProjectFile* CCircuitViews::GetFile(size uiIndex) { return mapsFiles.SafeGetPtr(uiIndex); }
SProjectFile* CCircuitViews::GetOwnFile(void) { return mapsFiles.GetPtr(0); }
CArrayChars* CCircuitViews::GetMessages(void) { return &maszMessages; }
bool CCircuitViews::AreFilesAsSaved(void) const { return mbFilesAsSaved; }


//////////////////////////////////////////////////////////////////////////
//
// The included file at the path, NULL if the project hasn't it.
//
//////////////////////////////////////////////////////////////////////////
SProjectFile* CCircuitViews::FindFile(const char* szFullPath)
{
	size	i;

	for (i = 1; i < mapsFiles.NumElements(); i++)
	{
		if (IsSamePath(mapsFiles.GetPtr(i)->szPath.Text(), szFullPath))
		{
			return mapsFiles.GetPtr(i);
		}
	}
	return NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// The circuit that stands for the file in those that include it: the one
// set, or else its first.  NULL if it has none.
//
//////////////////////////////////////////////////////////////////////////
CCircuitView* CCircuitViews::GetMain(SProjectFile* psFile)
{
	return (psFile->pcMain != NULL) ? psFile->pcMain : GetFirst(psFile);
}


CCircuitView* CCircuitViews::GetFirst(SProjectFile* psFile)
{
	size	i;

	for (i = 0; i < mapcCircuits.NumElements(); i++)
	{
		if (mapcCircuits.GetPtr(i)->GetFile() == psFile)
		{
			return mapcCircuits.GetPtr(i);
		}
	}
	return NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// Makes the circuit the main one of its file.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitViews::SetMain(CCircuitView* pcCircuit)
{
	pcCircuit->GetFile()->pcMain = pcCircuit;
}


//////////////////////////////////////////////////////////////////////////
//
// The files the file includes itself: those it says it does, and then the
// others its circuits' instances are of.  Added to paszPaths.  With
// bUsedOnly, only those of its circuits' instances.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitViews::GetIncludes(SProjectFile* psFile, CArrayChars* paszPaths, bool bUsedOnly)
{
	size			i;
	size			j;
	CCircuitView*	pcCircuit;
	const char*		szPath;

	for (i = 0; !bUsedOnly && (i < psFile->aszIncludes.NumElements()); i++)
	{
		paszPaths->AddIfUnique(psFile->aszIncludes.GetText(i));
	}
	for (i = 0; i < mapcCircuits.NumElements(); i++)
	{
		pcCircuit = mapcCircuits.GetPtr(i);
		for (j = 0; (pcCircuit->GetFile() == psFile) && (j < pcCircuit->NumComponents()); j++)
		{
			if (pcCircuit->GetComponent(j)->GetCircuitInstanceView() != NULL)
			{
				szPath = ((CSubcircuitInstanceView*)pcCircuit->GetComponent(j))->GetFile();
				if (!StrEmpty(szPath))
				{
					paszPaths->AddIfUnique(szPath);
				}
			}
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Whether the file includes the one at the path, itself or through
// others.
//
//////////////////////////////////////////////////////////////////////////
bool CCircuitViews::FileIncludes(SProjectFile* psFile, const char* szFullPath)
{
	CArrayChars	aszVisited;
	bool		bIncludes;

	aszVisited.Init();
	bIncludes = FileIncludes(psFile, szFullPath, &aszVisited);
	aszVisited.Kill();
	return bIncludes;
}


//noinspection FacilityCopy, NearDuplicate: like those named only in its loop and early end; it walks the project's files.
bool CCircuitViews::FileIncludes(SProjectFile* psFile, const char* szFullPath, CArrayChars* paszVisited)
{
	CArrayChars		aszIncludes;
	size			i;
	SProjectFile*	psIncluded;
	bool			bIncludes;

	bIncludes = false;
	aszIncludes.Init();
	GetIncludes(psFile, &aszIncludes);
	for (i = 0; (i < aszIncludes.NumElements()) && !bIncludes; i++)
	{
		bIncludes = IsSamePath(aszIncludes.GetText(i), szFullPath);
		if (!bIncludes && !paszVisited->Contains(aszIncludes.GetText(i)))
		{
			paszVisited->Add(aszIncludes.GetText(i));
			psIncluded = FindFile(aszIncludes.GetText(i));
			bIncludes = (psIncluded != NULL) && FileIncludes(psIncluded, szFullPath, paszVisited);
		}
	}
	aszIncludes.Kill();
	return bIncludes;
}


//////////////////////////////////////////////////////////////////////////
//
// Whether an instance of pcSubcircuit can be placed in pcCircuit.  One of
// the same file can, and another file's main circuit, unless it would then
// hold itself or its file include itself.
//
//////////////////////////////////////////////////////////////////////////
bool CCircuitViews::CanPlace(CCircuitView* pcSubcircuit, CCircuitView* pcCircuit)
{
	SProjectFile*	psFile;

	psFile = pcSubcircuit->GetFile();
	//noinspection SwappedArguments: asked that way round on purpose, whether the subcircuit holds the circuit.
	if ((pcSubcircuit == pcCircuit) || CircuitUses(pcSubcircuit, pcCircuit))
	{
		return false;
	}
	if (psFile == pcCircuit->GetFile())
	{
		return true;
	}
	if (psFile->IsOwn() || (GetMain(psFile) != pcSubcircuit))
	{
		return false;
	}
	return pcCircuit->GetFile()->IsOwn() || !FileIncludes(psFile, pcCircuit->GetFile()->szPath.Text());
}


//////////////////////////////////////////////////////////////////////////
//
// An instance made to go in pcCircuit refers to its subcircuit's file, if
// that isn't pcCircuit's.  Components that aren't instances are left.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitViews::SetInstanceFile(CComponentView* pcInstance, CCircuitView* pcCircuit)
{
	CCircuitView*	pcSubcircuit;

	if (pcInstance->GetCircuitInstanceView() != NULL)
	{
		pcSubcircuit = pcInstance->GetCircuitInstanceView()->GetInstanceCircuitView();
		((CSubcircuitInstanceView*)pcInstance)->SetFile((pcSubcircuit->GetFile() != pcCircuit->GetFile()) ? pcSubcircuit->GetFile()->szPath.Text() : "");
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Has psInto include the file, reading it and those it includes that the
// project hasn't.  szProjectFilename is the project's own, empty if it
// hasn't been saved.  NULL, with why in the messages and nothing changed,
// if the file can't be read or psInto would then include itself.
//
//////////////////////////////////////////////////////////////////////////
SProjectFile* CCircuitViews::Include(const char* szFilename, SProjectFile* psInto, const char* szProjectFilename)
{
	CChars			szPath;
	CChars			szProjectPath;
	size			uiFirstFile;
	SProjectFile*	psFile;
	bool			bResult;

	maszMessages.ReInit();
	GetFullPath(&szPath, szFilename);
	GetFullPath(&szProjectPath, szProjectFilename);
	uiFirstFile = mapsFiles.NumElements();
	psFile = FindFile(szPath.Text());
	bResult = !IsSamePath(szPath.Text(), szProjectPath.Text());
	if (bResult && (psFile == NULL))
	{
		psFile = AddFile(szPath.Text());
		ReadFile(psFile);
		bResult = !psFile->bMissing && ReadIncludedFiles(uiFirstFile, szProjectPath.Text());
	}
	else if (!bResult)
	{
		maszMessages.Add("A project can't include itself.");
	}
	if (bResult && ((psInto == psFile) || (!psInto->IsOwn() && FileIncludes(psFile, psInto->szPath.Text()))))
	{
		AddMessage(&maszMessages, psInto->szPath.Text(), " can't include ", szPath.Text(), ", which includes it.");
		bResult = false;
	}
	szProjectPath.Kill();
	szPath.Kill();
	if (!bResult)
	{
		RemoveFilesFrom(uiFirstFile);
		return NULL;
	}
	if (!SetInstanceCircuitViews())
	{
		RemoveFilesFrom(uiFirstFile);
		return NULL;
	}
	psInto->aszIncludes.AddIfUnique(psFile->szPath.Text());
	return psFile;
}


//////////////////////////////////////////////////////////////////////////
//
// Takes the files from uiFile on, just added, out again with their
// circuits.  No other circuit has an instance of theirs yet.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitViews::RemoveFilesFrom(size uiFile)
{
	size			i;
	SProjectFile*	psFile;

	for (i = mapsFiles.NumElements(); i > uiFile; i--)
	{
		KillCircuits(mapsFiles.GetPtr(i - 1));
	}
	for (i = mapsFiles.NumElements(); i > uiFile; i--)
	{
		psFile = mapsFiles.GetPtr(i - 1);
		mapsFiles.RemoveAt(i - 1);
		SafeKill(psFile);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Takes the included file out with its circuits, which no other file's has
// an instance of.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitViews::RemoveFile(SProjectFile* psFile)
{
	KillCircuits(psFile);
	mapsFiles.RemoveAt(mapsFiles.Find(psFile));
	SafeKill(psFile);
}


//////////////////////////////////////////////////////////////////////////
//
// Whether the project includes the file itself, not only through others.
//
//////////////////////////////////////////////////////////////////////////
bool CCircuitViews::CanRemoveInclude(SProjectFile* psFile)
{
	CArrayChars	aszIncludes;
	bool		bIncludes;

	if (psFile->IsOwn())
	{
		return false;
	}
	aszIncludes.Init();
	GetIncludes(GetOwnFile(), &aszIncludes);
	bIncludes = aszIncludes.Contains(psFile->szPath.Text());
	aszIncludes.Kill();
	return bIncludes;
}


//////////////////////////////////////////////////////////////////////////
//
// The project no longer includes the file, whose instances have been taken
// out of its circuits.  papsUnused is given the files that nothing includes
// then, for RemoveFile: the file itself unless another one includes it, and
// those only it included.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitViews::RemoveInclude(SProjectFile* psFile, CArrayProjectFilePtr* papsUnused)
{
	size	i;

	GetOwnFile()->aszIncludes.Remove(psFile->szPath.Text());
	for (i = 1; i < mapsFiles.NumElements(); i++)
	{
		if (!FileIncludes(GetOwnFile(), mapsFiles.GetPtr(i)->szPath.Text()))
		{
			papsUnused->Add(mapsFiles.GetPtr(i));
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Whether the circuit of the key can be moved to a file of its own (see
// MoveToFile), szProjectFilename being the project's, empty if it has
// none.  If it can't, pszReason (initialised) is given why.
//
//////////////////////////////////////////////////////////////////////////
bool CCircuitViews::CanMoveToFile(const char* szKey, const char* szFilename, const char* szProjectFilename, CChars* pszReason)
{
	CCircuitView*	pcCircuit;
	CChars			szPath;
	CChars			szProjectPath;

	pcCircuit = Get(szKey);
	if (pcCircuit == NULL)
	{
		pszReason->Append("There is no subcircuit called ");
		pszReason->Append(szKey);
		pszReason->Append('.');
		return false;
	}
	if (GetMain(pcCircuit->GetFile()) == pcCircuit)
	{
		pszReason->Append(pcCircuit->GetTypeName());
		pszReason->Append(pcCircuit->GetFile()->IsOwn() ? " is the project's main circuit, which stays in its file." : " is in a file of its own already.");
		return false;
	}
	GetFullPath(&szPath, szFilename);
	GetFullPath(&szProjectPath, szProjectFilename);
	if (szPath.Empty() || (FindFile(szPath.Text()) != NULL) || IsSamePath(szPath.Text(), szProjectPath.Text()))
	{
		pszReason->Append(szPath.Empty() ? "The file needs a name." : "That file is one of the project's already.");
	}
	szProjectPath.Kill();
	szPath.Kill();
	return pszReason->Empty();
}


//////////////////////////////////////////////////////////////////////////
//
// Moves the circuit to a file of its own, whose main circuit it is, with
// those of its file that it uses: the file it was in includes it, and its
// instances there are of that file.  A circuit it uses that something else
// in the old file does too stays there, and the new file has a copy.  Not
// while anything is simulated; CanMoveToFile first.  The file isn't written.
//
//////////////////////////////////////////////////////////////////////////
SProjectFile* CCircuitViews::MoveToFile(CCircuitView* pcCircuit, const char* szFilename)
{
	CArrayCircuitViewPtr		apcMoved;
	CArrayCircuitViewPtr		apcCopied;
	CChars						szPath;
	SProjectFile*				psOld;
	SProjectFile*				psNew;
	CCircuitView*				pcCopy;
	CSubcircuitInstanceView*	pcInstance;
	size						i;
	size						j;

	apcMoved.Init();
	apcCopied.Init();
	GetMovedCircuits(pcCircuit, &apcMoved, &apcCopied);

	psOld = pcCircuit->GetFile();
	GetFullPath(&szPath, szFilename);
	psNew = AddNewFile(szPath.Text());
	psOld->aszIncludes.AddIfUnique(szPath.Text());
	szPath.Kill();
	for (i = 0; i < apcMoved.NumElements(); i++)
	{
		ChangeFile(apcMoved.GetPtr(i), psNew);
	}
	for (i = 0; i < apcCopied.NumElements(); i++)
	{
		pcCopy = CopyToFile(apcCopied.GetPtr(i), psNew);
		if (pcCopy == NULL)
		{
			psNew = NULL;
			break;
		}
	}

	//The moved circuits' instances are of the copies, and the old file's instances of the new one's main circuit.
	for (i = 0; (psNew != NULL) && (i < mapcCircuits.NumElements()); i++)
	{
		for (j = 0; j < mapcCircuits.GetPtr(i)->NumComponents(); j++)
		{
			if (mapcCircuits.GetPtr(i)->GetComponent(j)->GetCircuitInstanceView() != NULL)
			{
				pcInstance = (CSubcircuitInstanceView*)mapcCircuits.GetPtr(i)->GetComponent(j);
				if ((mapcCircuits.GetPtr(i)->GetFile() == psNew) && (apcCopied.Find(pcInstance->GetInstanceCircuitView()) != ARRAY_ELEMENT_NOT_FOUND))
				{
					pcInstance->ChangeToCopy(Get(psNew, pcInstance->GetTypeName()));
				}
				else if ((mapcCircuits.GetPtr(i)->GetFile() == psOld) && (pcInstance->GetInstanceCircuitView() == pcCircuit))
				{
					pcInstance->SetFile(psNew->szPath.Text());
				}
			}
		}
	}
	apcCopied.Kill();
	apcMoved.Kill();
	return ((psNew != NULL) && SetInstanceCircuitViews()) ? psNew : NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// The circuit and those of its file it uses, into initialised arrays: those
// that move with it, it first, and those that stay as well, being the
// file's main circuit or used by one that stays.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitViews::GetMovedCircuits(CCircuitView* pcCircuit, CArrayCircuitViewPtr* papcMoved, CArrayCircuitViewPtr* papcCopied)
{
	size			i;
	size			j;
	CCircuitView*	pcOther;
	bool			bStays;
	bool			bAny;

	papcMoved->Add(pcCircuit);
	for (i = 0; i < mapcCircuits.NumElements(); i++)
	{
		pcOther = mapcCircuits.GetPtr(i);
		if ((pcOther != pcCircuit) && (pcOther->GetFile() == pcCircuit->GetFile()) && CircuitUses(pcCircuit, pcOther))
		{
			papcMoved->Add(pcOther);
		}
	}
	bAny = true;
	while (bAny)
	{
		bAny = false;
		for (i = papcMoved->NumElements(); i > 1; i--)
		{
			pcOther = papcMoved->GetPtr(i - 1);
			bStays = (GetMain(pcOther->GetFile()) == pcOther);
			for (j = 0; (j < mapcCircuits.NumElements()) && !bStays; j++)
			{
				bStays = (mapcCircuits.GetPtr(j)->GetFile() == pcOther->GetFile()) && (papcMoved->Find(mapcCircuits.GetPtr(j)) == ARRAY_ELEMENT_NOT_FOUND) && CircuitUsesDirectly(mapcCircuits.GetPtr(j), pcOther);
			}
			if (bStays)
			{
				papcMoved->RemoveAt(i - 1);
				papcCopied->Add(pcOther);
				bAny = true;
			}
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Puts the circuit in the file, after its others, and its tests with it.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitViews::ChangeFile(CCircuitView* pcCircuit, SProjectFile* psFile)
{
	pcCircuit->GetFile()->cTests.MoveCircuit(pcCircuit->GetTypeName(), &psFile->cTests);
	mapcCircuits.RemoveAt(mapcCircuits.Find(pcCircuit));
	pcCircuit->SetFile(psFile);
	mapcCircuits.Add(pcCircuit);
}


//////////////////////////////////////////////////////////////////////////
//
// A copy of the circuit in the file, its instances still without their
// subcircuits.
//
//////////////////////////////////////////////////////////////////////////
CCircuitView* CCircuitViews::CopyToFile(CCircuitView* pcCircuit, SProjectFile* psFile)
{
	CXMLWriter		cWriter;
	CMarkup			cMarkup;
	CMarkupTag*		pcRoot;
	CCircuitView*	pcCopy;

	cWriter.Init();
	SaveCircuitXML(pcCircuit, &cWriter);
	cMarkup.Init();
	pcRoot = ReadCircuitTextRoot(&cMarkup, cWriter.GetText(), pcCircuit->GetTypeName(), "Circuit");
	pcCopy = (pcRoot != NULL) ? Add(pcCircuit->GetTypeName(), psFile) : NULL;
	if ((pcCopy != NULL) && !pcCopy->LoadXML(pcRoot->GetTag("Circuit")))
	{
		pcCopy = NULL;
	}
	cMarkup.Kill();
	cWriter.Kill();
	return pcCopy;
}


//////////////////////////////////////////////////////////////////////////
//
// Every circuit's key, in order, into an initialised array.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitViews::GetKeys(CArrayChars* paszKeys)
{
	size	i;

	for (i = 0; i < mapcCircuits.NumElements(); i++)
	{
		paszKeys->Add(mapcCircuits.GetPtr(i)->GetKey());
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The key now of the circuit that was szKey when GetKeys gave
// paszKeysBefore, after a change that renamed a circuit or moved some to
// another file, or an undo or redo of one.  A circuit moved keeps its name,
// and one renamed its place in the order.  NULL if it's gone.
//
//////////////////////////////////////////////////////////////////////////
const char* CCircuitViews::FollowKey(CArrayChars* paszKeysBefore, const char* szKey)
{
	size			i;
	const char*		szTypeName;
	CCircuitView*	pcFound;
	CCircuitView*	pcRenamed;
	size			uiFound;
	size			uiDiffering;

	if (Get(szKey) != NULL)
	{
		return Get(szKey)->GetKey();
	}
	szTypeName = strrchr(szKey, CIRCUIT_KEY_SEPARATOR);
	szTypeName = (szTypeName != NULL) ? &szTypeName[1] : szKey;
	pcFound = NULL;
	uiFound = 0;
	pcRenamed = NULL;
	uiDiffering = 0;
	for (i = 0; i < mapcCircuits.NumElements(); i++)
	{
		if ((StringCompare(mapcCircuits.GetPtr(i)->GetTypeName(), szTypeName) == 0) && !paszKeysBefore->Contains(mapcCircuits.GetPtr(i)->GetKey()))
		{
			pcFound = mapcCircuits.GetPtr(i);
			uiFound++;
		}
		if ((i < paszKeysBefore->NumElements()) && !paszKeysBefore->Get(i)->Equals(mapcCircuits.GetPtr(i)->GetKey()))
		{
			uiDiffering++;
			pcRenamed = paszKeysBefore->Get(i)->Equals(szKey) ? mapcCircuits.GetPtr(i) : pcRenamed;
		}
	}
	if (uiFound == 1)
	{
		return pcFound->GetKey();
	}
	return ((uiDiffering == 1) && (pcRenamed != NULL) && (paszKeysBefore->NumElements() == mapcCircuits.NumElements())) ? pcRenamed->GetKey() : NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// The file's circuits, and their top paths.  They're not simulated, nor
// in others' circuits.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitViews::KillCircuits(SProjectFile* psFile)
{
	size			i;
	CCircuitView*	pcCircuit;

	for (i = mapcCircuits.NumElements(); i > 0; i--)
	{
		pcCircuit = mapcCircuits.GetPtr(i - 1);
		if (pcCircuit->GetFile() == psFile)
		{
			mcViewPaths.RemovePathsThrough(pcCircuit);
			mapcCircuits.RemoveAt(i - 1);
			SafeKill(pcCircuit);
		}
	}
	psFile->pcMain = NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// Reads the files that the files from uiFirstFile on include and the
// project hasn't, and those they include.  False if one includes itself,
// or the project, whose file is szProjectPath (empty for none), which the
// messages say.
//
//////////////////////////////////////////////////////////////////////////
bool CCircuitViews::ReadIncludedFiles(size uiFirstFile, const char* szProjectPath)
{
	size			i;
	size			j;
	CArrayChars		aszIncludes;
	SProjectFile*	psFile;
	bool			bResult;

	bResult = true;
	for (i = uiFirstFile; i < mapsFiles.NumElements(); i++)
	{
		aszIncludes.Init();
		GetIncludes(mapsFiles.GetPtr(i), &aszIncludes);
		for (j = 0; j < aszIncludes.NumElements(); j++)
		{
			if (!StrEmpty(szProjectPath) && IsSamePath(aszIncludes.GetText(j), szProjectPath))
			{
				AddMessage(&maszMessages, szProjectPath, " includes itself", mapsFiles.GetPtr(i)->IsOwn() ? "" : ", through ", mapsFiles.GetPtr(i)->szPath.Text(), ".");
				bResult = false;
			}
			else if (FindFile(aszIncludes.GetText(j)) == NULL)
			{
				ReadFile(AddFile(aszIncludes.GetText(j)));
			}
		}
		aszIncludes.Kill();
	}
	for (i = (uiFirstFile > 0) ? uiFirstFile : 1; i < mapsFiles.NumElements(); i++)
	{
		psFile = mapsFiles.GetPtr(i);
		if (FileIncludes(psFile, psFile->szPath.Text()))
		{
			AddMessage(&maszMessages, psFile->szPath.Text(), " includes itself.");
			bResult = false;
		}
		if (psFile->bMissing && (GetMain(psFile) == NULL))
		{
			MakeMissingCircuit(psFile);
		}
	}
	return bResult;
}


//////////////////////////////////////////////////////////////////////////
//
// The file's circuits, read from it.  If it can't be read it's missing,
// with no circuits, and the messages say so.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitViews::ReadFile(SProjectFile* psFile)
{
	CFileUtil	cFileUtil;
	bool		bExists;

	bExists = cFileUtil.Exists(psFile->szPath.Text());
	if (bExists && ReadFileCircuits(psFile))
	{
		psFile->uiContents = HashFileContents(psFile->szPath.Text());
		psFile->uiCircuits = HashFileCircuits(psFile);
		return;
	}
	KillCircuits(psFile);
	psFile->aszIncludes.ReInit();
	psFile->bMissing = true;
	AddMessage(&maszMessages, psFile->szPath.Text(), bExists ? " isn't a circuit that can be read" : " wasn't found", ": what is placed from it is empty until it is.");
}


bool CCircuitViews::ReadFileCircuits(SProjectFile* psFile)
{
	CXMLFile	cFile;
	CMarkupTag*	pcRoot;
	bool		bResult;

	cFile.Init();
	pcRoot = ReadCircuitFileRoot(&cFile, psFile->szPath.Text(), "Circuits");
	bResult = (pcRoot != NULL) && LoadFileXML(psFile, pcRoot->GetTag("Circuits"), psFile->szPath.Text()) && (GetMain(psFile) != NULL);
	cFile.Kill();
	return bResult;
}


//////////////////////////////////////////////////////////////////////////
//
// A missing file's main circuit: the pins that the first instance of it was
// saved with, and that instance's name for it.  Named after the file, with
// no pins, if there's no instance.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitViews::MakeMissingCircuit(SProjectFile* psFile)
{
	size						i;
	size						j;
	CCircuitView*				pcCircuit;
	CSubcircuitInstanceView*	pcInstance;
	CFileUtil					cFileUtil;
	CChars						szName;

	for (i = 0; i < mapcCircuits.NumElements(); i++)
	{
		pcCircuit = mapcCircuits.GetPtr(i);
		for (j = 0; j < pcCircuit->NumComponents(); j++)
		{
			if (pcCircuit->GetComponent(j)->GetCircuitInstanceView() != NULL)
			{
				pcInstance = (CSubcircuitInstanceView*)pcCircuit->GetComponent(j);
				if (IsSamePath(pcInstance->GetFile(), psFile->szPath.Text()))
				{
					pcCircuit = Add(pcInstance->GetTypeName(), psFile);
					if (pcInstance->GetKeptPins() != NULL)
					{
						pcCircuit->CopyPins(pcInstance->GetKeptPins());
					}
					return;
				}
			}
		}
	}
	szName.Init();
	psFile->AppendName(&szName);
	cFileUtil.RemoveExtension(&szName);
	Add(szName.Text(), psFile);
	szName.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// A <Circuits> element (see the class).  szFilename is the file it's for,
// or NULL for the whole project, for undo.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitViews::SaveXML(CXMLWriter* pcWriter, const char* szFilename)
{
	size	i;

	pcWriter->Begin("Circuits");
	if ((szFilename != NULL) && (mapsFiles.NumElements() > 1))
	{
		pcWriter->Attribute("included", (int64)HashIncludedCircuits());
	}
	SaveCircuitsXML(GetOwnFile(), pcWriter, szFilename);
	for (i = 1; (szFilename == NULL) && (i < mapsFiles.NumElements()); i++)
	{
		SaveIncludedXML(mapsFiles.GetPtr(i), pcWriter, mapsFiles.GetPtr(i)->uiContents, mapsFiles.GetPtr(i)->uiCircuits);
	}
	pcWriter->End();
}


//////////////////////////////////////////////////////////////////////////
//
// The <File> element of an included file, for undo.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitViews::SaveIncludedXML(SProjectFile* psFile, CXMLWriter* pcWriter, uint64 uiContents, uint64 uiCircuits)
{
	pcWriter->Begin("File");
	pcWriter->Attribute("path", psFile->szPath.Text());
	pcWriter->Attribute("missing", psFile->bMissing);
	pcWriter->Attribute("contents", (int64)uiContents);
	pcWriter->Attribute("circuits", (int64)uiCircuits);
	SaveCircuitsXML(psFile, pcWriter, NULL);
	pcWriter->End();
}


//////////////////////////////////////////////////////////////////////////
//
// The file in papsFiles at the path, NULL if there is none.
//
//////////////////////////////////////////////////////////////////////////
static SProjectFile* FindProjectFile(CArrayProjectFilePtr* papsFiles, const char* szPath)
{
	size	i;

	for (i = 0; i < papsFiles->NumElements(); i++)
	{
		if (IsSamePath(papsFiles->GetPtr(i)->szPath.Text(), szPath))
		{
			return papsFiles->GetPtr(i);
		}
	}
	return NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// As SaveXML for undo, with the files papsConverted of pcConverted in
// place of those of the project at the same paths, its own being
// szProjectFilename, and those of them it hasn't as well.  What the files
// were saved as stays, so those replaced are written when the project is.
// It says its included circuits aren't as they were, so what was
// simulated and selected in them isn't kept.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitViews::SaveReplacedXML(CXMLWriter* pcWriter, CCircuitViews* pcConverted, CArrayProjectFilePtr* papsConverted, const char* szProjectFilename)
{
	size			i;
	SProjectFile*	psFile;
	SProjectFile*	psConverted;
	SProjectFile*	psReplaced;
	CChars			szProjectPath;

	GetFullPath(&szProjectPath, szProjectFilename);
	for (i = 0; i < papsConverted->NumElements(); i++)
	{
		psConverted = papsConverted->GetPtr(i);
		psReplaced = IsSamePath(psConverted->szPath.Text(), szProjectPath.Text()) ? GetOwnFile() : FindFile(psConverted->szPath.Text());
		if (psReplaced != NULL)
		{
			pcConverted->KeepReplaced(psConverted, psReplaced, GetMain(psReplaced));
		}
	}
	pcWriter->Begin("Circuits");
	pcWriter->Attribute("included", (int64)~HashIncludedCircuits());
	psConverted = FindProjectFile(papsConverted, szProjectPath.Text());
	if (psConverted != NULL)
	{
		pcConverted->SaveCircuitsXML(psConverted, pcWriter, NULL);
	}
	else
	{
		SaveCircuitsXML(GetOwnFile(), pcWriter, NULL);
	}
	for (i = 1; i < mapsFiles.NumElements(); i++)
	{
		psFile = mapsFiles.GetPtr(i);
		psConverted = FindProjectFile(papsConverted, psFile->szPath.Text());
		if (psConverted != NULL)
		{
			pcConverted->SaveIncludedXML(psConverted, pcWriter, psFile->bMissing ? psConverted->uiContents : psFile->uiContents, psFile->uiCircuits);
		}
		else
		{
			SaveIncludedXML(psFile, pcWriter, psFile->uiContents, psFile->uiCircuits);
		}
	}
	for (i = 0; i < papsConverted->NumElements(); i++)
	{
		psConverted = papsConverted->GetPtr(i);
		if ((FindFile(psConverted->szPath.Text()) == NULL) && !IsSamePath(psConverted->szPath.Text(), szProjectPath.Text()))
		{
			pcConverted->SaveIncludedXML(psConverted, pcWriter, psConverted->uiContents, 0);
		}
	}
	pcWriter->End();
	szProjectPath.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The <Circuits> element of an included file, as the file has it, with what
// it was converted from and its tests unless bSource is false.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitViews::SaveFileXML(SProjectFile* psFile, CXMLWriter* pcWriter, bool bSource)
{
	pcWriter->Begin("Circuits");
	SaveCircuitsXML(psFile, pcWriter, psFile->szPath.Text(), bSource);
	pcWriter->End();
}


//////////////////////////////////////////////////////////////////////////
//
// The file's attributes, includes, what it was converted from, the marks on
// its faults and its tests (with bSource) and circuits into the element
// begun, with paths relative to szFilename's folder, or in full if it's
// NULL.  A file's includes are in order of their paths, however they came to
// be there.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitViews::SaveCircuitsXML(SProjectFile* psFile, CXMLWriter* pcWriter, const char* szFilename, bool bSource)
{
	size			i;
	CArrayChars		aszIncludes;
	CChars			szDirectory;

	if (psFile->ePowerUpState != PUS_Zero)
	{
		pcWriter->Attribute("powerUp", gaszPowerUpStateNames[psFile->ePowerUpState]);
		pcWriter->Attribute("powerUpSeed", (int64)psFile->uiPowerUpSeed);
	}
	if (GetMain(psFile) != GetFirst(psFile))
	{
		pcWriter->Attribute("main", GetMain(psFile)->GetTypeName());
	}

	aszIncludes.Init();
	GetIncludes(psFile, &aszIncludes, szFilename != NULL);
	if (szFilename != NULL)
	{
		GetFileDirectory(&szDirectory, szFilename);
		for (i = 0; i < aszIncludes.NumElements(); i++)
		{
			ChangeFilePath(aszIncludes.Get(i), szDirectory.Text(), true);
		}
		szDirectory.Kill();
		aszIncludes.QuickSort();
	}
	for (i = 0; i < aszIncludes.NumElements(); i++)
	{
		pcWriter->Begin("Include");
		pcWriter->Attribute("file", aszIncludes.GetText(i));
		pcWriter->End();
	}
	aszIncludes.Kill();
	if (bSource && !psFile->sSource.IsEmpty())
	{
		psFile->sSource.SaveXML(pcWriter, szFilename);
		psFile->cMarks.SaveXML(pcWriter);
	}
	if (bSource)
	{
		SaveTests(psFile, pcWriter, szFilename);
	}
	SaveFileCircuits(psFile, pcWriter, szFilename);
}


//////////////////////////////////////////////////////////////////////////
//
// The file's tests, with their parts' paths as SaveFileCircuits'.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitViews::SaveTests(SProjectFile* psFile, CXMLWriter* pcWriter, const char* szFilename)
{
	CChars	szDirectory;

	if (szFilename == NULL)
	{
		psFile->cTests.SaveXML(pcWriter);
		return;
	}
	GetFileDirectory(&szDirectory, szFilename);
	psFile->cTests.ChangeFilePaths(szDirectory.Text(), true);
	psFile->cTests.SaveXML(pcWriter);
	psFile->cTests.ChangeFilePaths(szDirectory.Text(), false);
	szDirectory.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Each of the file's circuits, with the paths in them relative to
// szFilename's folder, or in full if it's NULL.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitViews::SaveFileCircuits(SProjectFile* psFile, CXMLWriter* pcWriter, const char* szFilename)
{
	size	i;

	if (szFilename != NULL)
	{
		ChangeFilePaths(psFile, szFilename, true);
	}
	for (i = 0; i < mapcCircuits.NumElements(); i++)
	{
		if (mapcCircuits.GetPtr(i)->GetFile() == psFile)
		{
			mapcCircuits.GetPtr(i)->SaveXML(pcWriter);
		}
	}
	if (szFilename != NULL)
	{
		ChangeFilePaths(psFile, szFilename, false);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Adds the circuits of a <Circuits> element of the file szFilename, or NULL
// for one with every path in full (an undo's), and reads the files it
// includes and hasn't.  The messages are those of this load.  False if a
// circuit can't be read, when what was read before it stays, or a file
// includes itself.
//
//////////////////////////////////////////////////////////////////////////
bool CCircuitViews::LoadXML(CMarkupTag* pcCircuitsTag, const char* szFilename)
{
	CChars	szProjectPath;
	int64	iHash;
	bool	bResult;

	maszMessages.ReInit();
	if (!pcCircuitsTag->Is("Circuits"))
	{
		return gcLogger.Error2(__METHOD__, " Expected a [Circuits] element, not [", pcCircuitsTag->GetName(), "].", NULL);
	}
	if (!LoadFileXML(GetOwnFile(), pcCircuitsTag, szFilename) || !LoadSavedFilesXML(pcCircuitsTag))
	{
		return false;
	}
	GetFullPath(&szProjectPath, (szFilename != NULL) ? szFilename : "");
	bResult = ReadIncludedFiles(0, szProjectPath.Text());
	szProjectPath.Kill();
	mbFilesAsSaved = (pcCircuitsTag->GetStringAttribute("included") == NULL) || (pcCircuitsTag->GetInt64Attribute("included", &iHash) && ((uint64)iHash == HashIncludedCircuits()));
	if (!bResult)
	{
		return gcLogger.Error2(__METHOD__, " ", maszMessages.Tail()->Text(), NULL);
	}
	if (!SetInstanceCircuitViews())
	{
		return false;
	}
	CheckPlugs();
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// A message for each plug in the project's own circuits that doesn't join its
// two connectors pin for pin.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitViews::CheckPlugs(void)
{
	size			i;
	size			j;
	CCircuitView*	pcCircuit;
	CPlugView*		pcPlug;
	CChars			szPlug;
	CChars			szFault;

	for (i = 0; i < NumCircuits(); i++)
	{
		pcCircuit = Get(i);
		for (j = 0; pcCircuit->GetFile()->IsOwn() && (j < pcCircuit->NumComponents()); j++)
		{
			pcPlug = pcCircuit->GetComponent(j)->GetPlugView();
			szFault.Init();
			if ((pcPlug != NULL) && pcPlug->AppendFault(pcCircuit, &szFault))
			{
				szPlug.Init();
				pcPlug->GetEnd(0)->Append(&szPlug);
				szPlug.Append(" to ");
				pcPlug->GetEnd(1)->Append(&szPlug);
				AddMessage(&maszMessages, "The plug from ", szPlug.Text(), " doesn't fit: ", szFault.Text(), ".");
				szPlug.Kill();
			}
			szFault.Kill();
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The included files' circuits as SaveXML writes them for undo.
//
//////////////////////////////////////////////////////////////////////////
bool CCircuitViews::LoadSavedFilesXML(CMarkupTag* pcCircuitsTag)
{
	STagIterator	sIter;
	CMarkupTag*		pcTag;
	SProjectFile*	psFile;
	int64			iContents;
	int64			iCircuits;

	pcTag = pcCircuitsTag->GetTag("File", &sIter);
	while (pcTag != NULL)
	{
		if (StrEmpty(pcTag->GetStringAttribute("path")) || !pcTag->GetInt64Attribute("contents", &iContents) || !pcTag->GetInt64Attribute("circuits", &iCircuits))
		{
			return gcLogger.Error2(__METHOD__, " A [File] needs a path, contents and circuits.", NULL);
		}
		psFile = AddFile(pcTag->GetStringAttribute("path"));
		if (!pcTag->GetBoolAttribute("missing", &psFile->bMissing) || !LoadFileXML(psFile, pcTag, NULL))
		{
			return gcLogger.Error2(__METHOD__, " [File] [", psFile->szPath.Text(), "] couldn't be read.", NULL);
		}
		psFile->uiContents = (uint64)iContents;
		psFile->uiCircuits = (uint64)iCircuits;
		pcTag = pcCircuitsTag->GetNextTag(&sIter);
	}
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// The file's attributes, includes and circuits from the element, their
// paths relative to szFilename's folder unless it's NULL.  Stops at the
// first circuit it can't read; what was read before it stays.  Every
// circuit needs a type, and no two of a file the same.
//
//////////////////////////////////////////////////////////////////////////
bool CCircuitViews::LoadFileXML(SProjectFile* psFile, CMarkupTag* pcCircuitsTag, const char* szFilename)
{
	STagIterator	sIter;
	CMarkupTag*		pcTag;
	CCircuitView*	pcCircuit;
	int				iState;
	int64			iSeed;

	if (pcCircuitsTag->GetStringAttribute("powerUp") != NULL)
	{
		iState = LoadStateName(pcCircuitsTag, "powerUp", gaszPowerUpStateNames, POWER_UP_STATES);
		if ((iState < 0) || !LoadStateInt64(pcCircuitsTag, "powerUpSeed", 0, 0xFFFFFFFFLL, &iSeed))
		{
			return false;
		}
		psFile->ePowerUpState = (EPowerUpState)iState;
		psFile->uiPowerUpSeed = (uint32)iSeed;
	}

	pcTag = pcCircuitsTag->GetTag(&sIter);
	while (pcTag != NULL)
	{
		if (pcTag->Is("Circuit"))
		{
			pcCircuit = Add(pcTag->GetStringAttribute("type"), psFile);
			if ((pcCircuit == NULL) || !pcCircuit->LoadXML(pcTag))
			{
				return false;
			}
		}
		else if (pcTag->Is("Include") && !StrEmpty(pcTag->GetStringAttribute("file")))
		{
			psFile->aszIncludes.Add(pcTag->GetStringAttribute("file"));
		}
		else if (pcTag->Is("Schematic") && psFile->sSource.IsEmpty())
		{
			if (!psFile->sSource.LoadXML(pcTag))
			{
				return false;
			}
		}
		else if (pcTag->Is("FaultMark"))
		{
			if (!psFile->cMarks.LoadXML(pcTag))
			{
				return false;
			}
		}
		else if (pcTag->Is("Test"))
		{
			if (!psFile->cTests.LoadXML(pcTag))
			{
				return false;
			}
		}
		else if (!pcTag->Is("File") || !psFile->IsOwn())
		{
			return gcLogger.Error2(__METHOD__, " Expected a [Circuit] element, an [Include] with a file, one [Schematic], a [FaultMark] or a [Test], not [", pcTag->GetName(), "].", NULL);
		}
		pcTag = pcCircuitsTag->GetNextTag(&sIter);
	}
	if (pcCircuitsTag->GetStringAttribute("main") != NULL)
	{
		psFile->pcMain = Get(psFile, pcCircuitsTag->GetStringAttribute("main"));
		if (psFile->pcMain == NULL)
		{
			return gcLogger.Error2(__METHOD__, " There is no main circuit [", pcCircuitsTag->GetStringAttribute("main"), "].", NULL);
		}
	}
	if (szFilename != NULL)
	{
		ChangeFilePaths(psFile, szFilename, false);
	}
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// The paths in the file's circuits (see CCircuitView::ChangeFilePaths) made
// relative to szFilename's folder, or full from it; its includes', its tests'
// and its schematic's only made full, as they are always kept.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitViews::ChangeFilePaths(SProjectFile* psFile, const char* szFilename, bool bRelative)
{
	size	i;
	CChars	szDirectory;

	for (i = 0; i < mapcCircuits.NumElements(); i++)
	{
		if (mapcCircuits.GetPtr(i)->GetFile() == psFile)
		{
			mapcCircuits.GetPtr(i)->ChangeFilePaths(szFilename, bRelative);
		}
	}
	if (!bRelative)
	{
		GetFileDirectory(&szDirectory, szFilename);
		psFile->cTests.ChangeFilePaths(szDirectory.Text(), false);
		for (i = 0; i < psFile->aszIncludes.NumElements(); i++)
		{
			ChangeFilePath(psFile->aszIncludes.Get(i), szDirectory.Text(), false);
		}
		ChangeFilePath(&psFile->sSource.szSchematic, szDirectory.Text(), false);
		szDirectory.Kill();
	}
}


//////////////////////////////////////////////////////////////////////////
//
// A hash of the included file's circuits as they'd be saved in it, 0 for a
// missing one.
//
//////////////////////////////////////////////////////////////////////////
uint64 CCircuitViews::HashFileCircuits(SProjectFile* psFile)
{
	CXMLWriter	cWriter;
	uint64		uiHash;

	if (psFile->bMissing)
	{
		return 0;
	}
	cWriter.Init();
	SaveFileXML(psFile, &cWriter);
	uiHash = FNVHash64(cWriter.GetText(), strlen(cWriter.GetText()));
	cWriter.Kill();
	return uiHash;
}


//////////////////////////////////////////////////////////////////////////
//
// The file's circuits are now as they were converted from its schematic.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitViews::SetConverted(SProjectFile* psFile)
{
	psFile->sSource.uiConverted = HashConvertedCircuits(psFile);
}


//////////////////////////////////////////////////////////////////////////
//
// Whether the file's circuits have been changed since they were converted
// from its schematic.  One that wasn't converted counts as edited.
//
//////////////////////////////////////////////////////////////////////////
bool CCircuitViews::IsEdited(SProjectFile* psFile)
{
	return psFile->sSource.IsEmpty() || (psFile->sSource.uiConverted != HashConvertedCircuits(psFile));
}


//////////////////////////////////////////////////////////////////////////
//
// The file, just converted, is to replace psReplaced, whose main circuit is
// pcReplaced, maybe of other CCircuitViews.  It powers up as that does and has
// its marks on faults.  If
// no symbol of the board has placed its pins, they're shown on an instance
// where the old one's are, by the connectors' pins they stand for, so what
// draws it keeps its wires.
// A side with a pin the old one hasn't has its pins in order, without
// gaps.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitViews::KeepReplaced(SProjectFile* psFile, SProjectFile* psReplaced, CCircuitView* pcReplaced)
{
	CArrayTemplatePtr<CPinView>	apcPins;
	CArrayTemplatePtr<CPinView>	apcReplaced;
	CPinView*					pcPin;
	CPinView*					pcOld;
	bool						abNew[4];
	size						i;
	size						j;

	psFile->ePowerUpState = psReplaced->ePowerUpState;
	psFile->uiPowerUpSeed = psReplaced->uiPowerUpSeed;
	psFile->cMarks.Copy(&psReplaced->cMarks);
	psFile->cTests.Copy(&psReplaced->cTests);
	if (psFile->sSource.bPinsPlaced || !psReplaced->sSource.bPinsPlaced)
	{
		SetConverted(psFile);
		return;
	}
	for (i = 0; i < 4; i++)
	{
		abNew[i] = false;
	}
	apcPins.Init();
	apcReplaced.Init();
	GetCircuitPinViews(GetMain(psFile), &apcPins);
	GetCircuitPinViews(pcReplaced, &apcReplaced);
	for (i = 0; i < apcPins.NumElements(); i++)
	{
		pcPin = apcPins.GetPtr(i);
		pcOld = NULL;
		for (j = 0; (j < apcReplaced.NumElements()) && (pcOld == NULL); j++)
		{
			pcOld = pcPin->SharesConnectorPin(apcReplaced.GetPtr(j)) ? apcReplaced.GetPtr(j) : NULL;
		}
		if (pcOld != NULL)
		{
			pcPin->SetSubcircuitAppearance(pcOld->GetAlignment(), pcOld->GetAnchour(), pcOld->GetWeight(), pcOld->IsInverting(), pcOld->IsClockNotch());
		}
		else if ((pcPin->GetAlignment() >= PA_Left) && (pcPin->GetAlignment() <= PA_Bottom))
		{
			abNew[pcPin->GetAlignment() - PA_Left] = true;
		}
	}
	apcReplaced.Kill();
	apcPins.Kill();
	for (i = 0; i < 4; i++)
	{
		GetMain(psFile)->SetPinPositions((EPinAlignment)(PA_Left + i), abNew[i] ? 0 : pcReplaced->GetPinPositions((EPinAlignment)(PA_Left + i)));
	}
	psFile->sSource.bPinsPlaced = true;
	SetConverted(psFile);
}


//////////////////////////////////////////////////////////////////////////
//
// A hash of the file's circuits with the paths in them from the
// schematic's folder, so it's the same for the project's own file, which
// doesn't know its path, and wherever the files are.
//
//////////////////////////////////////////////////////////////////////////
uint64 CCircuitViews::HashConvertedCircuits(SProjectFile* psFile)
{
	CXMLWriter	cWriter;
	uint64		uiHash;

	cWriter.Init();
	cWriter.Begin("Circuits");
	SaveFileCircuits(psFile, &cWriter, psFile->sSource.szSchematic.Text());
	cWriter.End();
	uiHash = FNVHash64(cWriter.GetText(), strlen(cWriter.GetText()));
	cWriter.Kill();
	return uiHash;
}


//////////////////////////////////////////////////////////////////////////
//
// A hash of all the included files' circuits, whatever order they're in and
// whatever they were converted from.
//
//////////////////////////////////////////////////////////////////////////
uint64 CCircuitViews::HashIncludedCircuits(void)
{
	size					i;
	CXMLWriter				cWriter;
	uint64					uiHash;
	CArrayProjectFilePtr	apsFiles;

	uiHash = 0;
	apsFiles.Init();
	GetUsedFiles(&apsFiles);
	for (i = 1; i < apsFiles.NumElements(); i++)
	{
		cWriter.Init();
		SaveFileXML(apsFiles.GetPtr(i), &cWriter, false);
		uiHash += apsFiles.GetPtr(i)->bMissing ? 0 : FNVHash64(cWriter.GetText(), strlen(cWriter.GetText()));
		cWriter.Kill();
	}
	apsFiles.Kill();
	return uiHash;
}


//////////////////////////////////////////////////////////////////////////
//
// The project's own file, and then every file that has an instance in those
// before it: those a saved project includes, itself or through others.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitViews::GetUsedFiles(CArrayProjectFilePtr* papsFiles)
{
	CArrayChars		aszIncludes;
	SProjectFile*	psFile;
	size			i;
	size			j;

	papsFiles->Add(GetOwnFile());
	for (i = 0; i < papsFiles->NumElements(); i++)
	{
		aszIncludes.Init();
		GetIncludes(papsFiles->GetPtr(i), &aszIncludes, true);
		for (j = 0; j < aszIncludes.NumElements(); j++)
		{
			psFile = FindFile(aszIncludes.GetText(j));
			if ((psFile != NULL) && (papsFiles->Find(psFile) == ARRAY_ELEMENT_NOT_FOUND))
			{
				papsFiles->Add(psFile);
			}
		}
		aszIncludes.Kill();
	}
}
