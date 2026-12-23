/** ---------------- COPYRIGHT NOTICE, DISCLAIMER, and LICENSE ------------- **

Copyright (c) 2026 Andrew Paterson

This file is part of The Codaphela Project: Codaphela KicadImporterLib

Codaphela KicadImporterLib is free software: you can redistribute it and/or modify
it under the terms of the GNU Lesser General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Codaphela KicadImporterLib is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU Lesser General Public License for more details.

You should have received a copy of the GNU Lesser General Public License
along with Codaphela KicadImporterLib.  If not, see <http://www.gnu.org/licenses/>.

** ------------------------------------------------------------------------ **/
#include <stdlib.h>
#include <string.h>
#include "BaseLib/FileUtil.h"
#include "BaseLib/TextFile.h"
#include "BaseLib/FNVHash.h"
#include "BaseLib/XMLFile.h"
#include "BaseLib/StringHelper.h"
#include "LogicimLib/CircuitFile.h"
#include "LogicimLib/CircuitViews.h"
#include "KicadSchemBoards.h"
#include "KicadSchemBoardFiles.h"


#define KICAD_SCHEM_EXTENSION	".kicad_sch"
#define KICAD_SCHEM_CONVERTED	"<Schematic file="  //In a LogiCim file, what it was converted from (SCircuitSource).
#define KICAD_SCHEM_SHEET_FILE	"\"Sheetfile\" \""  //A sheet's property that names its schematic, as it's written.


//////////////////////////////////////////////////////////////////////////
//
// The schematic's file name without its directory and ".kicad_sch".
//
//////////////////////////////////////////////////////////////////////////
void GetKicadSchemBoardName(const char* szSchematic, CChars* pszName)
{
	CFileUtil	cFileUtil;
	CChars		szDirectory;

	pszName->Init();
	szDirectory.Init();
	cFileUtil.SplitPath(szSchematic, pszName, &szDirectory);
	szDirectory.Kill();
	if (pszName->EndsWith(".kicad_sch"))
	{
		pszName->RemoveFromEnd(10);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The path with the last folder named szFolder in it named szNewFolder
// instead, and the file's extension szNewExtension, not szExtension.  False,
// with nothing in pszNew (initialised), if it has no such folder or
// extension.
//
//////////////////////////////////////////////////////////////////////////
static bool ChangeBoardFolder(const char* szPath, const char* szFolder, const char* szNewFolder, const char* szExtension, const char* szNewExtension, CChars* pszNew)
{
	CChars	szFixed;
	CChars	szFind;
	size	uiFolder;
	size	uiLength;

	szFixed.Init(szPath);
	szFixed.Replace('\\', '/');
	szFind.Init("/");
	szFind.Append(szFolder);
	szFind.Append('/');
	uiFolder = szFixed.FindFromEnd(szFind.Text());
	uiLength = strlen(szFolder);
	szFind.Kill();
	if ((uiFolder != ARRAY_ELEMENT_NOT_FOUND) && szFixed.EndsWith(szExtension))
	{
		szFixed.RemoveFromEnd(strlen(szExtension));
		pszNew->AppendSubString(szFixed.Text(), 0, uiFolder + 1);
		pszNew->Append(szNewFolder);
		pszNew->Append(&szFixed.Text()[uiFolder + 1 + uiLength]);
		pszNew->Append(szNewExtension);
	}
	szFixed.Kill();
	return !pszNew->Empty();
}


//////////////////////////////////////////////////////////////////////////
//
// The LogiCim file that the board of the schematic, by its full path, is
// converted to.  False, with pszFile (initialised) empty, if the schematic
// isn't under a Kicad folder.
//
//////////////////////////////////////////////////////////////////////////
bool GetKicadSchemBoardFile(const char* szSchematic, CChars* pszFile)
{
	return ChangeBoardFolder(szSchematic, KICAD_SCHEM_FOLDER, KICAD_SCHEM_LOGICIM_FOLDER, KICAD_SCHEM_EXTENSION, ".xml", pszFile);
}


//////////////////////////////////////////////////////////////////////////
//
// The schematic that is converted to the LogiCim file, whether it's there or
// not.  False, with pszSchematic (initialised) empty, if the file isn't
// under a LogiCim folder.
//
//////////////////////////////////////////////////////////////////////////
bool GetBoardFileKicadSchem(const char* szFile, CChars* pszSchematic)
{
	return ChangeBoardFolder(szFile, KICAD_SCHEM_LOGICIM_FOLDER, KICAD_SCHEM_FOLDER, ".xml", KICAD_SCHEM_EXTENSION, pszSchematic);
}


//////////////////////////////////////////////////////////////////////////
//
// A hash of the schematic and, with paszVisited, of the sheets drawn on it
// that aren't in it, which are part of the board.  Line ends don't count, as
// Git may change them.
//
//////////////////////////////////////////////////////////////////////////
static uint64 HashKicadSchematic(const char* szSchematic, CArrayChars* paszVisited)
{
	CFileUtil	cFileUtil;
	char*		szContents;
	char*		szText;
	CChars		szSheet;
	uint64		uiHash;
	const char*	sz;
	const char*	szEnd;
	size		uiSize;
	size		uiLength;
	size		i;

	paszVisited->Add(szSchematic);
	szContents = cFileUtil.Exists(szSchematic) ? (char*)cFileUtil.ReadAll(szSchematic, &uiSize) : NULL;
	if (szContents == NULL)
	{
		return 0;
	}
	szText = (char*)malloc(uiSize + 1);
	uiLength = 0;
	for (i = 0; i < uiSize; i++)
	{
		if (szContents[i] != '\r')
		{
			szText[uiLength] = szContents[i];
			uiLength++;
		}
	}
	szText[uiLength] = '\0';
	free(szContents);
	uiHash = FNVHash64(szText, uiLength);
	for (sz = strstr(szText, KICAD_SCHEM_SHEET_FILE); sz != NULL; sz = strstr(szEnd, KICAD_SCHEM_SHEET_FILE))
	{
		sz += strlen(KICAD_SCHEM_SHEET_FILE);
		szEnd = strchr(sz, '"');
		if (szEnd == NULL)
		{
			break;
		}
		szSheet.Init(szSchematic);
		cFileUtil.RemoveLastFromPath(&szSheet);
		szSheet.Append('/');
		szSheet.AppendSubString(sz, 0, (size)(szEnd - sz));
		cFileUtil.FullPath(&szSheet);
		if (!paszVisited->Contains(szSheet.Text()))
		{
			uiHash = uiHash * 31 + HashKicadSchematic(szSheet.Text(), paszVisited);
		}
		szSheet.Kill();
	}
	free(szText);
	return uiHash;
}


//////////////////////////////////////////////////////////////////////////
//
// A hash of the schematic, by its full path, with the sheets drawn on it, to
// tell whether it has changed.  0 if it can't be read.
//
//////////////////////////////////////////////////////////////////////////
uint64 HashKicadSchematic(const char* szSchematic)
{
	CArrayChars	aszVisited;
	uint64		uiHash;

	aszVisited.Init();
	uiHash = HashKicadSchematic(szSchematic, &aszVisited);
	aszVisited.Kill();
	return uiHash;
}


//////////////////////////////////////////////////////////////////////////
//
// What has changed since the project's files were converted from their
// schematics, as text for whoever opened it: appended to pszText, for each
// kind of change a line saying what and how many, then the first
// uiMostOfEach boards a line each and one for how many more.  Nothing if
// nothing has.
//
//////////////////////////////////////////////////////////////////////////
void GetKicadSchemChangesText(CCircuitViews* pcCircuits, CChars* pszText, size uiMostOfEach)
{
	static const char*	aszKinds[] =
	{
		"Boards whose KiCad schematic has changed since they were converted",
		"Boards converted by an older LogiCim, which would convert them otherwise now",
		"Boards whose KiCad schematic isn't there any more",
	};
	CArrayChars		aaszBoards[3];
	SCircuitSource*	psSource;
	CChars			szName;
	uint64			uiHash;
	size			i;

	for (i = 0; i < 3; i++)
	{
		aaszBoards[i].Init();
	}
	for (i = 0; i < pcCircuits->NumFiles(); i++)
	{
		psSource = &pcCircuits->GetFile(i)->sSource;
		if (!psSource->IsEmpty())
		{
			GetKicadSchemBoardName(psSource->szSchematic.Text(), &szName);
			uiHash = HashKicadSchematic(psSource->szSchematic.Text());
			if (uiHash == 0)
			{
				aaszBoards[2].Add(szName.Text());
			}
			else if (uiHash != psSource->uiSchematic)
			{
				aaszBoards[0].Add(szName.Text());
			}
			else if (psSource->iMadeWith != KICAD_SCHEM_IMPORTER_VERSION)
			{
				aaszBoards[1].Add(szName.Text());
			}
			szName.Kill();
		}
	}
	for (i = 0; i < 3; i++)
	{
		AppendKicadSchemList(pszText, aszKinds[i], &aaszBoards[i], uiMostOfEach);
		aaszBoards[i].Kill();
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Whether the file says it was converted from a schematic, from its text: a
// folder can hold any XML.
//
//////////////////////////////////////////////////////////////////////////
//noinspection NearDuplicate: what is alike is reading a text file, a line of CTextFile each.
static bool IsConvertedBoardFile(const char* szFile)
{
	CTextFile	cFile;
	bool		bConverted;

	cFile.Init();
	bConverted = cFile.Read(szFile) && (strstr(cFile.Text(), KICAD_SCHEM_CONVERTED) != NULL);
	cFile.Kill();
	return bConverted;
}


//////////////////////////////////////////////////////////////////////////
//
// Appended to pszText, if there are any: what they are and how many, then
// the first uiMost of them a line each, and a line for how many more.
//
//////////////////////////////////////////////////////////////////////////
void AppendKicadSchemList(CChars* pszText, const char* szWhat, CArrayChars* paszItems, size uiMost)
{
	size	i;

	if (paszItems->NumElements() == 0)
	{
		return;
	}
	pszText->Append(szWhat);
	pszText->Append(": ");
	pszText->Append(paszItems->NumElements());
	pszText->AppendNewLine();
	for (i = 0; (i < paszItems->NumElements()) && (i < uiMost); i++)
	{
		pszText->Append("    ");
		pszText->Append(paszItems->GetText(i));
		pszText->AppendNewLine();
	}
	if (paszItems->NumElements() > uiMost)
	{
		pszText->Append("    and ");
		pszText->Append(paszItems->NumElements() - uiMost);
		pszText->Append(" more");
		pszText->AppendNewLine();
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The LogiCim files under the folder, and in the folders in it, that were
// converted from KiCad and can be again, with the schematic of each.  Those
// edited since are left out, and those whose schematic has gone, and go in
// arrays of their own.  All are initialised.
//
//////////////////////////////////////////////////////////////////////////
void FindBoardsToConvert(const char* szFolder, CArrayChars* paszSchematics, CArrayChars* paszFiles, CArrayChars* paszEdited, CArrayChars* paszGone)
{
	CFileUtil		cFileUtil;
	CArrayChars		aszFiles;
	CCircuitViews	cCircuits;
	SProjectFile*	psFile;
	CChars			szPath;
	size			i;

	aszFiles.Init();
	cFileUtil.FindFilesWithExtension(szFolder, "xml", &aszFiles, true, false);
	aszFiles.QuickSort();
	for (i = 0; i < aszFiles.NumElements(); i++)
	{
		cCircuits.Init();
		if (IsConvertedBoardFile(aszFiles.GetText(i)) && LoadCircuitsFile(&cCircuits, NULL, NULL, NULL, aszFiles.GetText(i)))
		{
			psFile = cCircuits.GetOwnFile();
			GetFullPath(&szPath, aszFiles.GetText(i));
			if (cCircuits.IsEdited(psFile))
			{
				paszEdited->Add(szPath.Text());
			}
			else if (!cFileUtil.Exists(psFile->sSource.szSchematic.Text()))
			{
				paszGone->Add(szPath.Text());
			}
			else
			{
				paszSchematics->Add(psFile->sSource.szSchematic.Text());
				paszFiles->Add(szPath.Text());
			}
			szPath.Kill();
		}
		cCircuits.Kill();
	}
	aszFiles.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The schematics that the LogiCim files under the folder, and in the folders
// in it, were converted from, whether they're there or not, and whether the
// files were edited since or not.
//
//////////////////////////////////////////////////////////////////////////
void FindBoardSchematics(const char* szFolder, CArrayChars* paszSchematics)
{
	CFileUtil		cFileUtil;
	CArrayChars		aszFiles;
	CCircuitViews	cCircuits;
	size			i;

	aszFiles.Init();
	cFileUtil.FindFilesWithExtension(szFolder, "xml", &aszFiles, true, false);
	aszFiles.QuickSort();
	for (i = 0; i < aszFiles.NumElements(); i++)
	{
		cCircuits.Init();
		if (IsConvertedBoardFile(aszFiles.GetText(i)) && LoadCircuitsFile(&cCircuits, NULL, NULL, NULL, aszFiles.GetText(i)))
		{
			paszSchematics->Add(cCircuits.GetOwnFile()->sSource.szSchematic.Text());
		}
		cCircuits.Kill();
	}
	aszFiles.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Writes the files converted, each in place of the one that's there, of
// which it keeps what CCircuitViews::KeepReplaced says.  How many it wrote;
// those it couldn't are added to paszNotWritten.
//
//////////////////////////////////////////////////////////////////////////
size SaveConvertedBoards(CCircuitViews* pcConverted, CArrayProjectFilePtr* papsConverted, CArrayChars* paszNotWritten)
{
	CFileUtil		cFileUtil;
	CCircuitViews	cReplaced;
	SProjectFile*	psFile;
	size			uiWritten;
	size			i;

	uiWritten = 0;
	for (i = 0; i < papsConverted->NumElements(); i++)
	{
		psFile = papsConverted->GetPtr(i);
		cReplaced.Init();
		if (cFileUtil.Exists(psFile->szPath.Text()) && LoadCircuitsFile(&cReplaced, NULL, NULL, NULL, psFile->szPath.Text()))
		{
			pcConverted->KeepReplaced(psFile, cReplaced.GetOwnFile(), cReplaced.GetMain(cReplaced.GetOwnFile()));
		}
		cReplaced.Kill();
		if (SaveProjectFile(pcConverted, psFile))
		{
			uiWritten++;
		}
		else
		{
			paszNotWritten->Add(psFile->szPath.Text());
		}
	}
	return uiWritten;
}


//////////////////////////////////////////////////////////////////////////
//
// With files each board is converted to a file of its own (see
// GetKicadSchemBoardFile), and one whose file is there already is that, as
// it is.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemBoardImporter::SetFiles(void)
{
	mbFiles = true;
}


//////////////////////////////////////////////////////////////////////////
//
// The file that the board of the schematic goes in, into pszFile
// (initialised): the one Begin was given for it, which is converted even if
// it's there already (*pbConvert), or by where the schematic is.  False if
// it's to go with the board that draws it.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemBoardImporter::GetFile(const char* szSchematic, CChars* pszFile, bool* pbConvert)
{
	size	i;

	for (i = 0; i < maszSchematics.NumElements(); i++)
	{
		if (CompareFileNamesNTFS(maszSchematics.GetText(i), szSchematic) == 0)
		{
			pszFile->Append(maszFiles.GetText(i));
			*pbConvert = true;
			return true;
		}
	}
	*pbConvert = false;
	return mbFiles && GetKicadSchemBoardFile(szSchematic, pszFile);
}


//////////////////////////////////////////////////////////////////////////
//
// The board being converted now, the one that's asking for others.  NULL
// before the first.
//
//////////////////////////////////////////////////////////////////////////
CKicadSchemBoard* CKicadSchemBoardImporter::GetConverting(void)
{
	size	i;

	for (i = mapcBoards.NumElements(); i > 0; i--)
	{
		if (mapcBoards.GetPtr(i - 1)->IsConverting())
		{
			return mapcBoards.GetPtr(i - 1);
		}
	}
	return NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// The board from its LogiCim file, as it is there, with its connectors.
// Those it includes whose files have gone are converted again first.  NULL,
// and why in peFault, if the file can't be read, includes the board it's
// drawn on, or wasn't converted from a schematic.
//
//////////////////////////////////////////////////////////////////////////
CKicadSchemBoard* CKicadSchemBoardImporter::LoadBoard(const char* szSchematic, const char* szFile, SProjectFile* psInto, EKicadSchemBoardFault* peFault)
{
	CKicadSchemBoard*			pcBoard;
	SProjectFile*				psFile;
	CKicadSchemBoardConnector*	pcConnector;
	CCircuitConnector*			pcSaved;
	CPinView*					pcPin;
	size						i;
	size						j;

	*peFault = KSBF_File;
	pcBoard = NewMalloc<CKicadSchemBoard>();
	pcBoard->Init(szSchematic);
	pcBoard->SetFault(KSBF_File);
	mapcBoards.Add(pcBoard);
	pcBoard->SetConverting(true);
	ConvertMissingIncludes(szFile);
	pcBoard->SetConverting(false);
	psFile = mpcCircuits->Include(szFile, psInto, mszProjectFile.Text());
	if ((psFile == NULL) || psFile->bMissing || psFile->sSource.IsEmpty())
	{
		return NULL;
	}

	pcBoard->SetFile(psFile);
	pcBoard->SetCircuit(mpcCircuits->GetMain(psFile));
	for (i = 0; i < psFile->sSource.apcConnectors.NumElements(); i++)
	{
		pcSaved = psFile->sSource.apcConnectors.GetPtr(i);
		pcConnector = pcBoard->AddConnector(pcSaved->GetReference(), pcSaved->NumPins());
		for (j = 0; j < pcSaved->NumPlaces(); j++)
		{
			pcConnector->AddPlace(pcSaved->GetPlaceNumber(j), pcSaved->GetPlace(j));
			pcPin = FindConnectorPin(pcBoard->GetCircuit(), pcSaved->GetReference(), pcSaved->GetPlaceNumber(j));
			if (pcPin != NULL)
			{
				pcConnector->AddPin(pcSaved->GetPlaceNumber(j), pcPin);
			}
		}
	}
	if (psFile->sSource.bPinsPlaced || mpcCircuits->IsEdited(psFile))
	{
		pcBoard->SetKeepsPins();
	}
	return pcBoard;
}


//////////////////////////////////////////////////////////////////////////
//
// The boards that a LogiCim file and those it includes include that are to
// be converted: those Begin was given, and those whose own files aren't
// there but whose schematics are.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemBoardImporter::ConvertMissingIncludes(const char* szFile)
{
	CXMLFile				cFile;
	CMarkupTag*				pcRoot;
	CMarkupTag*				pcTag;
	STagIterator			sIter;
	CChars					szDirectory;
	CChars					szIncluded;
	CChars					szSchematic;
	CFileUtil				cFileUtil;
	EKicadSchemBoardFault	eFault;
	size					uiGiven;

	GetFileDirectory(&szDirectory, szFile);
	cFile.Init();
	pcRoot = ReadCircuitFileRoot(&cFile, szFile, "Circuits");
	pcTag = (pcRoot != NULL) ? pcRoot->GetTag("Circuits")->GetTag("Include", &sIter) : NULL;
	while (pcTag != NULL)
	{
		szIncluded.Init(pcTag->GetStringAttribute("file"));
		ChangeFilePath(&szIncluded, szDirectory.Text(), false);
		if (!szIncluded.Empty() && (mpcCircuits->FindFile(szIncluded.Text()) == NULL))
		{
			szSchematic.Init();
			uiGiven = 0;
			while ((uiGiven < maszFiles.NumElements()) && !IsSamePath(maszFiles.GetText(uiGiven), szIncluded.Text()))
			{
				uiGiven++;
			}
			if (uiGiven < maszFiles.NumElements())
			{
				GetBoard(maszSchematics.GetText(uiGiven), NULL, &eFault);
			}
			else if (cFileUtil.Exists(szIncluded.Text()))
			{
				ConvertMissingIncludes(szIncluded.Text());
			}
			else if (GetBoardFileKicadSchem(szIncluded.Text(), &szSchematic) && cFileUtil.Exists(szSchematic.Text()))
			{
				GetBoard(szSchematic.Text(), NULL, &eFault);
			}
			szSchematic.Kill();
		}
		szIncluded.Kill();
		pcTag = pcRoot->GetTag("Circuits")->GetNextTag(&sIter);
	}
	cFile.Kill();
	szDirectory.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Every board's file, once its circuit has been laid out, is told what it
// was converted from.  One that was there already is only told where its pins
// are, if a symbol of the board has just placed them.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemBoardImporter::FinishFiles(void)
{
	size				i;
	size				j;
	size				k;
	CKicadSchemBoard*	pcBoard;
	SProjectFile*		psFile;
	CCircuitConnector*	pcSaved;

	for (i = 0; i < mapcBoards.NumElements(); i++)
	{
		pcBoard = mapcBoards.GetPtr(i);
		psFile = pcBoard->GetFile();
		if ((pcBoard->GetCircuit() == NULL) || (mpcCircuits->GetMain(psFile) != pcBoard->GetCircuit()))
		{
			continue;
		}
		if (pcBoard->IsConverted())
		{
			psFile->sSource.szSchematic.Set(pcBoard->GetSchematic());
			psFile->sSource.iMadeWith = KICAD_SCHEM_IMPORTER_VERSION;
			psFile->sSource.uiSchematic = HashKicadSchematic(pcBoard->GetSchematic());
			for (j = 0; j < pcBoard->NumConnectors(); j++)
			{
				pcSaved = psFile->sSource.AddConnector(pcBoard->GetConnector(j)->GetReference(), pcBoard->GetConnector(j)->NumPins());
				for (k = 0; k < pcBoard->GetConnector(j)->NumPlaces(); k++)
				{
					pcSaved->AddPlace(pcBoard->GetConnector(j)->GetPlaceNumber(k), pcBoard->GetConnector(j)->GetPlace(k));
				}
			}
		}
		if (pcBoard->IsConverted() || pcBoard->IsPlaced())
		{
			psFile->sSource.bPinsPlaced = pcBoard->IsPlaced();
			mpcCircuits->SetConverted(psFile);
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The files that boards were converted to, for those given to be converted
// again and any that they draw which had no file, into an initialised array.
// Not those that were there already.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemBoardImporter::GetConvertedFiles(CArrayProjectFilePtr* papsFiles)
{
	size	i;

	for (i = 0; i < mapcBoards.NumElements(); i++)
	{
		if (mapcBoards.GetPtr(i)->IsConverted() && !mapcBoards.GetPtr(i)->IsSheet() && (papsFiles->Find(mapcBoards.GetPtr(i)->GetFile()) == ARRAY_ELEMENT_NOT_FOUND))
		{
			papsFiles->Add(mapcBoards.GetPtr(i)->GetFile());
		}
	}
}

