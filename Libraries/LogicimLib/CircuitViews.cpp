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
#include "BaseLib/PointerFunctions.h"
#include "BaseLib/Logger.h"
#include "BaseLib/StringHelper.h"
#include "SubcircuitInstanceView.h"
#include "CircuitViews.h"


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CCircuitViews::Init(void)
{
	mapsFiles.Init();
	mapcCircuits.Init();
	mcViewPaths.Init();
	maszMessages.Init();
	mbFilesAsSaved = true;
	AddFile("");
}


//////////////////////////////////////////////////////////////////////////
//
// The simulations keep their components and traces.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitViews::Kill(void)
{
	size			i;
	CCircuitView*	pcCircuit;
	SProjectFile*	psFile;

	maszMessages.Kill();
	mcViewPaths.Kill();
	for (i = 0; i < mapcCircuits.NumElements(); i++)
	{
		pcCircuit = mapcCircuits.GetPtr(i);
		SafeKill(pcCircuit);
	}
	mapcCircuits.Kill();
	for (i = 0; i < mapsFiles.NumElements(); i++)
	{
		psFile = mapsFiles.GetPtr(i);
		SafeKill(psFile);
	}
	mapsFiles.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// A new, empty circuit in the project's own file.
//
//////////////////////////////////////////////////////////////////////////
CCircuitView* CCircuitViews::Add(const char* szTypeName)
{
	return Add(szTypeName, GetOwnFile());
}


//////////////////////////////////////////////////////////////////////////
//
// A new, empty circuit in the file, after its others, and its top path.
// NULL if the type name is empty or another circuit of the file has it.
//
//////////////////////////////////////////////////////////////////////////
CCircuitView* CCircuitViews::Add(const char* szTypeName, SProjectFile* psFile)
{
	CCircuitView*	pcCircuit;
	size			uiFile;
	size			i;

	if (StrEmpty(szTypeName))
	{
		gcLogger.Error2(__METHOD__, " A circuit needs a type name.", NULL);
		return NULL;
	}
	if (Get(psFile, szTypeName) != NULL)
	{
		gcLogger.Error2(__METHOD__, " There is already a circuit [", szTypeName, "].", NULL);
		return NULL;
	}

	pcCircuit = NewMalloc<CCircuitView>();
	pcCircuit->Init();
	pcCircuit->SetTypeName(szTypeName);
	pcCircuit->SetFile(psFile);
	uiFile = mapsFiles.Find(psFile);
	for (i = mapcCircuits.NumElements(); (i > 0) && (mapsFiles.Find(mapcCircuits.GetPtr(i - 1)->GetFile()) > uiFile); i--)
	{
	}
	mapcCircuits.InsertAt(&pcCircuit, i);
	mcViewPaths.AddTop(pcCircuit);
	return pcCircuit;
}


//////////////////////////////////////////////////////////////////////////
//
// The project's circuit of the key (CCircuitView::GetKey), NULL if there's
// none.
//
//////////////////////////////////////////////////////////////////////////
//noinspection NearDuplicate: one looks by the whole key, the other by the file and the name in it.
CCircuitView* CCircuitViews::Get(const char* szKey)
{
	size			i;
	CCircuitView*	pcCircuit;

	for (i = 0; i < mapcCircuits.NumElements(); i++)
	{
		pcCircuit = mapcCircuits.GetPtr(i);
		//noinspection HelperBypassed: compares names, not paths, which IsSamePath compares as the system does.
		if (StringCompare(pcCircuit->GetKey(), szKey) == 0)
		{
			return pcCircuit;
		}
	}
	return NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// The file's circuit of the type name, NULL if it has none.
//
//////////////////////////////////////////////////////////////////////////
//noinspection NearDuplicate: one looks by the whole key, the other by the file and the name in it.
CCircuitView* CCircuitViews::Get(SProjectFile* psFile, const char* szTypeName)
{
	size			i;
	CCircuitView*	pcCircuit;

	for (i = 0; i < mapcCircuits.NumElements(); i++)
	{
		pcCircuit = mapcCircuits.GetPtr(i);
		//noinspection HelperBypassed: compares names, not paths, which IsSamePath compares as the system does.
		if ((pcCircuit->GetFile() == psFile) && (StringCompare(pcCircuit->GetTypeName(), szTypeName) == 0))
		{
			return pcCircuit;
		}
	}
	return NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// Whether the circuit of the key can be renamed szNewTypeName.  If it
// can't, pszReason (initialised, or NULL) is given why, as a sentence.
// Its own name again can.
//
//////////////////////////////////////////////////////////////////////////
bool CCircuitViews::CanRename(const char* szKey, const char* szNewTypeName, CChars* pszReason)
{
	CCircuitView*	pcCircuit;
	CCircuitView*	pcOther;

	pcCircuit = Get(szKey);
	pcOther = (StrEmpty(szNewTypeName) || (pcCircuit == NULL)) ? NULL : Get(pcCircuit->GetFile(), szNewTypeName);
	if (pszReason != NULL)
	{
		if (pcCircuit == NULL)
		{
			pszReason->Append("There is no subcircuit called ");
			pszReason->Append(szKey);
			pszReason->Append('.');
		}
		else if (StrEmpty(szNewTypeName))
		{
			pszReason->Append("A subcircuit needs a name.");
		}
		else if ((pcOther != NULL) && (pcOther != pcCircuit))
		{
			pszReason->Append("There is already a subcircuit called ");
			pszReason->Append(szNewTypeName);
			pszReason->Append('.');
		}
	}
	return (pcCircuit != NULL) && !StrEmpty(szNewTypeName) && ((pcOther == NULL) || (pcOther == pcCircuit));
}


//////////////////////////////////////////////////////////////////////////
//
// Renames the circuit of the key szNewTypeName, and every instance of it
// in the circuits (CSubcircuitInstanceView::FollowTypeName), which keep
// their boxes: CCircuitEditor::RenameCircuit lays them out again.  NULL, with
// the reason logged, if it can't be (see CanRename).
//
//////////////////////////////////////////////////////////////////////////
CCircuitView* CCircuitViews::Rename(const char* szKey, const char* szNewTypeName)
{
	CCircuitView*			pcCircuit;
	CChars					szReason;
	size					i;
	size					j;
	CComponentView*			pcComponent;
	CCircuitInstanceView*	pcInstanceView;

	szReason.Init();
	if (!CanRename(szKey, szNewTypeName, &szReason))
	{
		gcLogger.Error2(__METHOD__, " ", szReason.Text(), NULL);
		szReason.Kill();
		return NULL;
	}
	szReason.Kill();

	pcCircuit = Get(szKey);
	pcCircuit->GetFile()->cTests.RenameCircuit(pcCircuit->GetTypeName(), szNewTypeName);
	pcCircuit->SetTypeName(szNewTypeName);
	for (i = 0; i < mapcCircuits.NumElements(); i++)
	{
		for (j = 0; j < mapcCircuits.GetPtr(i)->NumComponents(); j++)
		{
			pcComponent = mapcCircuits.GetPtr(i)->GetComponent(j);
			pcInstanceView = pcComponent->GetCircuitInstanceView();
			if ((pcInstanceView != NULL) && (pcInstanceView->GetInstanceCircuitView() == pcCircuit))
			{
				((CSubcircuitInstanceView*)pcComponent)->FollowTypeName();
			}
		}
	}
	return pcCircuit;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
size CCircuitViews::NumCircuits(void) const { return mapcCircuits.NumElements(); }
CCircuitView* CCircuitViews::Get(size uiIndex) { return mapcCircuits.SafeGetPtr(uiIndex); }
CViewPaths* CCircuitViews::GetViewPaths(void) { return &mcViewPaths; }
CViewPath* CCircuitViews::GetTopPath(CCircuitView* pcCircuit) { return mcViewPaths.GetTop(pcCircuit); }


//////////////////////////////////////////////////////////////////////////
//
// Gives each instance of a subcircuit without its subcircuit the main
// circuit of its file, or the circuit of its type in the file it's in.
// Fails if it isn't here; the other instances still get theirs.
//
//////////////////////////////////////////////////////////////////////////
bool CCircuitViews::SetInstanceCircuitViews(void)
{
	size						i;
	size						j;
	CCircuitView*				pcCircuit;
	CCircuitInstanceView*		pcInstanceView;
	CSubcircuitInstanceView*	pcInstance;
	CCircuitView*				pcSubcircuit;
	bool						bResult;

	bResult = true;
	for (i = 0; i < mapcCircuits.NumElements(); i++)
	{
		pcCircuit = mapcCircuits.GetPtr(i);
		for (j = 0; j < pcCircuit->NumComponents(); j++)
		{
			pcInstanceView = pcCircuit->GetComponent(j)->GetCircuitInstanceView();
			if ((pcInstanceView != NULL) && (pcInstanceView->GetInstanceCircuitView() == NULL))
			{
				pcInstance = (CSubcircuitInstanceView*)pcCircuit->GetComponent(j);
				pcSubcircuit = FindInstanceCircuitView(pcInstance, pcCircuit->GetFile());
				if (pcSubcircuit == NULL)
				{
					bResult = gcLogger.Error2(__METHOD__, " Circuit [", pcCircuit->GetTypeName(), "] has an instance of unknown subcircuit [", pcInstance->GetTypeName(), "].", NULL);
				}
				else
				{
					bResult &= pcInstance->SetInstanceCircuitView(pcSubcircuit);
				}
			}
		}
	}
	return bResult;
}


//////////////////////////////////////////////////////////////////////////
//
// The subcircuit of an instance in a circuit of psFile, NULL if it isn't
// here.
//
//////////////////////////////////////////////////////////////////////////
CCircuitView* CCircuitViews::FindInstanceCircuitView(CSubcircuitInstanceView* pcInstance, SProjectFile* psFile)
{
	SProjectFile*	psIncluded;

	if (StrEmpty(pcInstance->GetFile()))
	{
		return Get(psFile, pcInstance->GetTypeName());
	}
	psIncluded = FindFile(pcInstance->GetFile());
	return (psIncluded != NULL) ? GetMain(psIncluded) : NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// The circuit's instances whose subcircuits have changed since they were
// laid out (CSubcircuitInstanceView::IsOutOfDate), into an initialised
// array.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitViews::GetInstancesOutOfDate(CCircuitView* pcCircuit, CArrayComponentViewPtr* papcInstances)
{
	size				i;
	CComponentView*		pcComponent;

	for (i = 0; i < pcCircuit->NumComponents(); i++)
	{
		pcComponent = pcCircuit->GetComponent(i);
		if ((pcComponent->GetCircuitInstanceView() != NULL) && ((CSubcircuitInstanceView*)pcComponent)->IsOutOfDate())
		{
			papcInstances->Add(pcComponent);
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Lays out every instance that is out of date for its subcircuit's pins
// now, in the box it has.  Its wires stay where they were:
// CCircuitEditor::LayOutChangedInstances is this with them following.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitViews::UpdateInstances(void)
{
	size					i;
	size					j;
	CArrayComponentViewPtr	apcInstances;

	for (i = 0; i < mapcCircuits.NumElements(); i++)
	{
		apcInstances.Init();
		GetInstancesOutOfDate(mapcCircuits.GetPtr(i), &apcInstances);
		for (j = 0; j < apcInstances.NumElements(); j++)
		{
			((CSubcircuitInstanceView*)apcInstances.GetPtr(j))->UpdatePins(NULL);
		}
		apcInstances.Kill();
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CCircuitViews::SetPowerUp(EPowerUpState ePowerUpState, uint32 uiSeed)
{
	GetOwnFile()->ePowerUpState = ePowerUpState;
	GetOwnFile()->uiPowerUpSeed = uiSeed;
}


//////////////////////////////////////////////////////////////////////////
//
// Before the simulation starts, so its chips come up as the project says.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitViews::ApplyPowerUp(CCircuitSimulation* pcSimulation)
{
	pcSimulation->SetPowerUpState(GetPowerUpState());
	pcSimulation->SetPowerUpSeed(GetPowerUpSeed());
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
EPowerUpState CCircuitViews::GetPowerUpState(void) { return GetOwnFile()->ePowerUpState; }
uint32 CCircuitViews::GetPowerUpSeed(void) { return GetOwnFile()->uiPowerUpSeed; }


//////////////////////////////////////////////////////////////////////////
//
// Whether the circuit holds an instance of the subcircuit, or of a
// subcircuit that does, all the way down.
//
//////////////////////////////////////////////////////////////////////////
bool CircuitUses(CCircuitView* pcCircuit, CCircuitView* pcSubcircuit)
{
	size					i;
	CCircuitInstanceView*	pcInstanceView;
	CCircuitView*			pcInstanceCircuit;

	for (i = 0; i < pcCircuit->NumComponents(); i++)
	{
		pcInstanceView = pcCircuit->GetComponent(i)->GetCircuitInstanceView();
		if (pcInstanceView != NULL)
		{
			pcInstanceCircuit = pcInstanceView->GetInstanceCircuitView();
			if ((pcInstanceCircuit == pcSubcircuit) || ((pcInstanceCircuit != NULL) && CircuitUses(pcInstanceCircuit, pcSubcircuit)))
			{
				return true;
			}
		}
	}
	return false;
}


//////////////////////////////////////////////////////////////////////////
//
// Whether the circuit has an instance of the subcircuit in it (not in its
// subcircuits).
//
//////////////////////////////////////////////////////////////////////////
bool CircuitUsesDirectly(CCircuitView* pcCircuit, CCircuitView* pcSubcircuit)
{
	size					i;
	CCircuitInstanceView*	pcInstanceView;

	for (i = 0; i < pcCircuit->NumComponents(); i++)
	{
		pcInstanceView = pcCircuit->GetComponent(i)->GetCircuitInstanceView();
		if ((pcInstanceView != NULL) && (pcInstanceView->GetInstanceCircuitView() == pcSubcircuit))
		{
			return true;
		}
	}
	return false;
}
