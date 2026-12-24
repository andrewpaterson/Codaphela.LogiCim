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
#include "BaseLib/Logger.h"
#include "BaseLib/FileUtil.h"
#include "BaseLib/TextFile.h"
#include "BaseLib/XMLFile.h"
#include "BaseLib/XMLParser.h"
#include "BaseLib/LogString.h"
#include "BaseLib/StringHelper.h"
#include "MicroprocessorLib/CircuitSimulation.h"
#include "SimulationStateXML.h"
#include "CircuitFile.h"


static CMarkupTag* CheckCircuitRoot(CMarkupTag* pcRoot, const char* szSource, const char* szContents);


//////////////////////////////////////////////////////////////////////////
//
// The root element every circuit file starts with.
//
//////////////////////////////////////////////////////////////////////////
static void BeginCircuitDocument(CXMLWriter* pcWriter)
{
	pcWriter->Begin("Logicim");
	pcWriter->Attribute("version", (int32)CIRCUIT_FILE_VERSION);
}


//////////////////////////////////////////////////////////////////////////
//
// Writes the document to the file and kills the writer.
//
//////////////////////////////////////////////////////////////////////////
static bool WriteCircuitDocument(CXMLWriter* pcWriter, const char* szFilename, const char* szMethod)
{
	bool	bResult;

	bResult = pcWriter->Write(szFilename);
	pcWriter->Kill();
	if (!bResult)
	{
		return gcLogger.Error2(szMethod, " Could not write [", szFilename, "].", NULL);
	}
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// The whole document; the writer must be initialised and empty.
//
//////////////////////////////////////////////////////////////////////////
void SaveCircuitXML(CCircuitView* pcCircuit, CXMLWriter* pcWriter)
{
	SaveCircuitXML(pcCircuit, NULL, NULL, pcWriter);
}


//////////////////////////////////////////////////////////////////////////
//
// The simulation may be NULL.  If not, it's saved as the path has it.
//
//////////////////////////////////////////////////////////////////////////
void SaveCircuitXML(CCircuitView* pcCircuit, CViewPath* pcViewPath, CCircuitSimulation* pcSimulation, CXMLWriter* pcWriter)
{
	BeginCircuitDocument(pcWriter);
	pcCircuit->SaveXML(pcWriter);
	if (pcSimulation != NULL)
	{
		SaveSimulationXML(pcWriter, pcCircuit, pcViewPath, pcSimulation);
	}
	pcWriter->End();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
bool SaveCircuitFile(CCircuitView* pcCircuit, const char* szFilename)
{
	return SaveCircuitFile(pcCircuit, NULL, NULL, szFilename);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
bool SaveCircuitFile(CCircuitView* pcCircuit, CViewPath* pcViewPath, CCircuitSimulation* pcSimulation, const char* szFilename)
{
	CXMLWriter	cWriter;

	cWriter.Init();
	pcCircuit->ChangeFilePaths(szFilename, true);
	SaveCircuitXML(pcCircuit, pcViewPath, pcSimulation, &cWriter);
	pcCircuit->ChangeFilePaths(szFilename, false);
	return WriteCircuitDocument(&cWriter, szFilename, __METHOD__);
}


//////////////////////////////////////////////////////////////////////////
//
// Reads the file and checks its root, which must hold an szContents
// element.  The file must be killed whatever this returns.
//
//////////////////////////////////////////////////////////////////////////
CMarkupTag* ReadCircuitFileRoot(CXMLFile* pcFile, const char* szFilename, const char* szContents)
{
	CFileUtil	cFileUtil;
	CChars		szName;
	CChars		szDirectory;
	bool		bResult;

	szName.Init();
	szDirectory.Init();
	cFileUtil.SplitPath(szFilename, &szName, &szDirectory);
	if (szDirectory.Empty())
	{
		szDirectory.Set(".");
	}
	bResult = pcFile->Read(szName.Text(), szDirectory.Text());
	szDirectory.Kill();
	szName.Kill();
	if (!bResult)
	{
		return NULL;
	}

	return CheckCircuitRoot(pcFile->mcMarkup.mpcDoc->GetRootTag(), szFilename, szContents);
}


//////////////////////////////////////////////////////////////////////////
//
// As ReadCircuitFileRoot, from a document in szText, such as a
// CXMLWriter's.  szSource names it in errors.  The markup must be
// initialised, and killed whatever this returns.
//
//////////////////////////////////////////////////////////////////////////
CMarkupTag* ReadCircuitTextRoot(CMarkup* pcMarkup, const char* szText, const char* szSource, const char* szContents)
{
	CXMLParser	cParser;
	ETristate	tResult;

	cParser.Init(szText, szSource, pcMarkup->mpcDoc, &gcLogger);
	tResult = cParser.Parse();
	cParser.Kill();
	if ((tResult != TRITRUE) || !pcMarkup->mpcDoc->FixReferences())
	{
		gcLogger.Error2(__METHOD__, " [", szSource, "] could not be read.", NULL);
		return NULL;
	}

	return CheckCircuitRoot(pcMarkup->mpcDoc->GetRootTag(), szSource, szContents);
}


//////////////////////////////////////////////////////////////////////////
//
// The root must be a <Logicim> of this version holding an szContents
// element.
//
//////////////////////////////////////////////////////////////////////////
static CMarkupTag* CheckCircuitRoot(CMarkupTag* pcRoot, const char* szSource, const char* szContents)
{
	int32	iVersion;

	if ((pcRoot == NULL) || !pcRoot->Is("Logicim"))
	{
		gcLogger.Error2(__METHOD__, " [", szSource, "] isn't a Logicim circuit.", NULL);
		return NULL;
	}
	if (!pcRoot->GetInt32Attribute("version", &iVersion) || (iVersion != CIRCUIT_FILE_VERSION))
	{
		gcLogger.Error2(__METHOD__, " [", szSource, "] is not version [", IntToString((int32)CIRCUIT_FILE_VERSION), "].", NULL);
		return NULL;
	}
	if (pcRoot->GetTag(szContents) == NULL)
	{
		gcLogger.Error2(__METHOD__, " [", szSource, "] has no [", szContents, "].", NULL);
		return NULL;
	}
	return pcRoot;
}


//////////////////////////////////////////////////////////////////////////
//
// Makes the loaded circuit in the simulation for the path: from the
// file's saved simulation if it has one of this circuit and bSaved,
// otherwise started afresh.
//
//////////////////////////////////////////////////////////////////////////
bool LoadCircuitFileSimulation(CMarkupTag* pcRoot, CCircuitView* pcCircuit, CViewPath* pcViewPath, CCircuitSimulation* pcSimulation, CFamilyVoltageConfigurationStore* pcFamilies, bool bSaved)
{
	CMarkupTag*	pcSimulationTag;
	char*		szCircuit;

	pcSimulationTag = bSaved ? pcRoot->GetTag("Simulation") : NULL;
	if (pcSimulationTag != NULL)
	{
		szCircuit = pcSimulationTag->GetStringAttribute("circuit");
		if (StringCompare((szCircuit != NULL) ? szCircuit : "", pcCircuit->GetTypeName()) != 0)
		{
			pcSimulationTag = NULL;
		}
	}

	if (pcSimulationTag == NULL)
	{
		return pcCircuit->CreateSimulation(pcViewPath, pcSimulation, pcFamilies, true);
	}
	if (!pcCircuit->CreateSimulation(pcViewPath, pcSimulation, pcFamilies, false))
	{
		return false;
	}
	return LoadSimulationXML(pcSimulationTag, pcCircuit, pcViewPath, pcSimulation);
}


//////////////////////////////////////////////////////////////////////////
//
// The views only; a saved simulation is ignored.
//
//////////////////////////////////////////////////////////////////////////
bool LoadCircuitFile(CCircuitView* pcCircuit, const char* szFilename)
{
	return LoadCircuitFile(pcCircuit, NULL, NULL, NULL, szFilename);
}


//////////////////////////////////////////////////////////////////////////
//
// Without a simulation (NULL) a saved one is ignored.
//
//////////////////////////////////////////////////////////////////////////
bool LoadCircuitFile(CCircuitView* pcCircuit, CViewPath* pcViewPath, CCircuitSimulation* pcSimulation, CFamilyVoltageConfigurationStore* pcFamilies, const char* szFilename)
{
	CXMLFile	cFile;
	CMarkupTag*	pcRoot;
	bool		bResult;

	cFile.Init();
	pcRoot = ReadCircuitFileRoot(&cFile, szFilename, "Circuit");
	if (pcRoot == NULL)
	{
		cFile.Kill();
		return false;
	}

	bResult = pcCircuit->LoadXML(pcRoot->GetTag("Circuit"));
	pcCircuit->ChangeFilePaths(szFilename, false);
	if (bResult && (pcSimulation != NULL))
	{
		bResult = LoadCircuitFileSimulation(pcRoot, pcCircuit, pcViewPath, pcSimulation, pcFamilies);
	}
	cFile.Kill();
	return bResult;
}


//////////////////////////////////////////////////////////////////////////
//
// The whole document of a project's circuits; the writer must be
// initialised and empty.  The simulation of the top circuit on its top
// path is saved unless the simulation is NULL.  With szFilename it's as
// that file has it; with NULL the included files' circuits are in it too
// (see CCircuitViews::SaveXML).
//
//////////////////////////////////////////////////////////////////////////
void SaveCircuitsXML(CCircuitViews* pcCircuits, CCircuitView* pcTop, CCircuitSimulation* pcSimulation, CXMLWriter* pcWriter, const char* szFilename)
{
	BeginCircuitDocument(pcWriter);
	pcCircuits->SaveXML(pcWriter, szFilename);
	if (pcSimulation != NULL)
	{
		SaveSimulationXML(pcWriter, pcTop, pcCircuits->GetTopPath(pcTop), pcSimulation);
	}
	pcWriter->End();
}


//////////////////////////////////////////////////////////////////////////
//
// The simulation may be NULL, as SaveCircuitsXML.
//
//////////////////////////////////////////////////////////////////////////
bool SaveCircuitsFile(CCircuitViews* pcCircuits, CCircuitView* pcTop, CCircuitSimulation* pcSimulation, const char* szFilename)
{
	CXMLWriter	cWriter;

	cWriter.Init();
	SaveCircuitsXML(pcCircuits, pcTop, pcSimulation, &cWriter, szFilename);
	return WriteCircuitDocument(&cWriter, szFilename, __METHOD__);
}


//////////////////////////////////////////////////////////////////////////
//
// Writes an included file with its circuits as they are now, and keeps
// what it then holds (see SProjectFile).
//
//////////////////////////////////////////////////////////////////////////
bool SaveProjectFile(CCircuitViews* pcCircuits, SProjectFile* psFile)
{
	CXMLWriter	cWriter;
	CFileUtil	cFileUtil;

	cFileUtil.TouchDir(psFile->szPath.Text(), true);
	cWriter.Init();
	BeginCircuitDocument(&cWriter);
	pcCircuits->SaveFileXML(psFile, &cWriter);
	cWriter.End();
	if (!WriteCircuitDocument(&cWriter, psFile->szPath.Text(), __METHOD__))
	{
		return false;
	}
	psFile->uiContents = HashFileContents(psFile->szPath.Text());
	psFile->uiCircuits = pcCircuits->HashFileCircuits(psFile);
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// Adds the file's circuits and those of the files it includes.  An
// instance whose subcircuit has changed in another file since has the pins
// it was saved with, so CCircuitViews::IsEdited answers for the file.
//
//////////////////////////////////////////////////////////////////////////
//noinspection NearDuplicate: what is alike is opening a LogiCim file and closing it.
bool LoadCircuitsFileAsSaved(CCircuitViews* pcCircuits, const char* szFilename)
{
	CXMLFile		cFile;
	CMarkupTag*		pcRoot;
	bool			bResult;

	cFile.Init();
	pcRoot = ReadCircuitFileRoot(&cFile, szFilename, "Circuits");
	bResult = (pcRoot != NULL) && pcCircuits->LoadXML(pcRoot->GetTag("Circuits"), szFilename);
	cFile.Kill();
	return bResult;
}


//////////////////////////////////////////////////////////////////////////
//
// Adds the file's circuits and those of the files it includes.  Without a
// simulation (NULL) a saved one is
// ignored.  With one, the circuit of key szTop is made in it on its top
// path: from the saved simulation if the file's is of that circuit,
// otherwise started afresh.
//
//////////////////////////////////////////////////////////////////////////
bool LoadCircuitsFile(CCircuitViews* pcCircuits, const char* szTop, CCircuitSimulation* pcSimulation, CFamilyVoltageConfigurationStore* pcFamilies, const char* szFilename)
{
	CXMLFile		cFile;
	CMarkupTag*		pcRoot;
	bool			bResult;
	CCircuitView*	pcTop;

	cFile.Init();
	pcRoot = ReadCircuitFileRoot(&cFile, szFilename, "Circuits");
	if (pcRoot == NULL)
	{
		cFile.Kill();
		return false;
	}

	bResult = pcCircuits->LoadXML(pcRoot->GetTag("Circuits"), szFilename);
	pcCircuits->UpdateInstances();
	if (bResult && (pcSimulation != NULL))
	{
		pcTop = pcCircuits->Get(szTop);
		if (pcTop == NULL)
		{
			bResult = gcLogger.Error2(__METHOD__, " [", szFilename, "] has no circuit [", szTop, "] to simulate.", NULL);
		}
		else
		{
			bResult = LoadCircuitFileSimulation(pcRoot, pcTop, pcCircuits->GetTopPath(pcTop), pcSimulation, pcFamilies, pcCircuits->AreFilesAsSaved());
		}
	}
	cFile.Kill();
	return bResult;
}


//////////////////////////////////////////////////////////////////////////
//
// Whether the text is in the file: a folder can hold any XML, and what a LogiCim
// file has is known by its elements.
//
//////////////////////////////////////////////////////////////////////////
//noinspection NearDuplicate: what is alike is reading a text file, a line of CTextFile each.
bool IsTextInFile(const char* szFile, const char* szText)
{
	CTextFile	cFile;
	bool		bIn;

	cFile.Init();
	bIn = cFile.Read(szFile) && (strstr(cFile.Text(), szText) != NULL);
	cFile.Kill();
	return bIn;
}
