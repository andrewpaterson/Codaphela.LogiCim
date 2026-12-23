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
#include "BaseLib/StringHelper.h"
#include "CircuitView.h"
#include "ProjectFile.h"
#include "SubcircuitInstanceView.h"
#include "ValueView.h"
#include "BoardConnectors.h"


//////////////////////////////////////////////////////////////////////////
//
//
//
//////////////////////////////////////////////////////////////////////////
void SConnectorPin::Init(const char* szPinNumber, CPinView* pcCircuitPin, CCircuitInstanceView* pcOnSocket)
{
	szNumber.Init(szPinNumber);
	pcPin = pcCircuitPin;
	pcSocket = pcOnSocket;
}


//////////////////////////////////////////////////////////////////////////
//
//
//
//////////////////////////////////////////////////////////////////////////
void SConnectorPin::Kill(void)
{
	szNumber.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//
//////////////////////////////////////////////////////////////////////////
void KillConnectorPins(CArrayConnectorPin* pasPins)
{
	size	i;

	for (i = 0; i < pasPins->NumElements(); i++)
	{
		pasPins->Get(i)->Kill();
	}
	pasPins->Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Whether the circuit has pins and nothing else.
//
//////////////////////////////////////////////////////////////////////////
bool IsSocket(CCircuitView* pcCircuit)
{
	size	i;

	for (i = 0; i < pcCircuit->NumComponents(); i++)
	{
		if (StringCompare(pcCircuit->GetComponent(i)->GetXMLName(), "Pin") != 0)
		{
			return false;
		}
	}
	return pcCircuit->NumComponents() > 0;
}


//////////////////////////////////////////////////////////////////////////
//
// What the board was converted from, NULL if it wasn't.  A file's other circuits
// aren't the board.
//
//////////////////////////////////////////////////////////////////////////
static SCircuitSource* GetBoardSource(CCircuitView* pcBoard)
{
	SProjectFile*	psFile;

	psFile = pcBoard->GetFile();
	if ((psFile == NULL) || psFile->sSource.IsEmpty() || ((psFile->pcMain != NULL) && (psFile->pcMain != pcBoard)))
	{
		return NULL;
	}
	return &psFile->sSource;
}


//////////////////////////////////////////////////////////////////////////
//
// The instance of a socket on the board with the name.  NULL if there's none.
//
//////////////////////////////////////////////////////////////////////////
static CCircuitInstanceView* FindBoardSocket(CCircuitView* pcBoard, const char* szName)
{
	size					i;
	CComponentView*			pcComponent;
	CCircuitInstanceView*	pcInstance;

	for (i = 0; i < pcBoard->NumComponents(); i++)
	{
		pcComponent = pcBoard->GetComponent(i);
		pcInstance = pcComponent->GetCircuitInstanceView();
		if ((pcInstance != NULL) && (StringCompare(pcComponent->GetName(), szName) == 0) && IsSocket(pcInstance->GetInstanceCircuitView()))
		{
			return pcInstance;
		}
	}
	return NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// The names of the board's connectors and then of its sockets.
//
//////////////////////////////////////////////////////////////////////////
void GetBoardConnectors(CCircuitView* pcBoard, CArrayChars* paszNames)
{
	SCircuitSource*			psSource;
	size					i;
	CComponentView*			pcComponent;
	CCircuitInstanceView*	pcInstance;

	psSource = GetBoardSource(pcBoard);
	for (i = 0; (psSource != NULL) && (i < psSource->apcConnectors.NumElements()); i++)
	{
		paszNames->Add(psSource->apcConnectors.GetPtr(i)->GetReference());
	}
	for (i = 0; i < pcBoard->NumComponents(); i++)
	{
		pcComponent = pcBoard->GetComponent(i);
		pcInstance = pcComponent->GetCircuitInstanceView();
		if ((pcInstance != NULL) && !StrEmpty(pcComponent->GetName()) && IsSocket(pcInstance->GetInstanceCircuitView()))
		{
			paszNames->Add(pcComponent->GetName());
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The pins of the board's connector, or of the socket on it, with the name.
// False if it has neither.
//
//////////////////////////////////////////////////////////////////////////
bool GetConnectorPins(CCircuitView* pcBoard, const char* szConnector, CArrayConnectorPin* pasPins)
{
	SCircuitSource*				psSource;
	CCircuitConnector*			pcConnector;
	CCircuitInstanceView*		pcSocket;
	CArrayTemplatePtr<CPinView>	apcPins;
	size						i;

	psSource = GetBoardSource(pcBoard);
	pcConnector = (psSource != NULL) ? psSource->GetConnector(szConnector) : NULL;
	if (pcConnector != NULL)
	{
		for (i = 0; i < pcConnector->NumPlaces(); i++)
		{
			pasPins->Add()->Init(pcConnector->GetPlaceNumber(i), FindConnectorPin(pcBoard, szConnector, pcConnector->GetPlaceNumber(i)), NULL);
		}
		return true;
	}

	pcSocket = FindBoardSocket(pcBoard, szConnector);
	if (pcSocket == NULL)
	{
		return false;
	}
	apcPins.Init();
	GetCircuitPinViews(pcSocket->GetInstanceCircuitView(), &apcPins);
	for (i = 0; i < apcPins.NumElements(); i++)
	{
		pasPins->Add()->Init(apcPins.GetPtr(i)->GetName(), apcPins.GetPtr(i), pcSocket);
	}
	apcPins.Kill();
	return true;
}

