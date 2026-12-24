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
#include "BaseLib/StringHelper.h"
#include "CircuitView.h"
#include "ValueView.h"
#include "SubcircuitInstanceView.h"
#include "ProjectFile.h"
#include "CircuitSource.h"


//////////////////////////////////////////////////////////////////////////
//
// uiNumPins is how many pins the connector has, on a net or not.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitConnector::Init(const char* szReference, size uiNumPins)
{
	mszReference.Init(szReference);
	muiNumPins = uiNumPins;
	maszPlaceNumbers.Init();
	masPlaces.Init();
	maszSupplies.Init();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CCircuitConnector::Kill(void)
{
	maszSupplies.Kill();
	masPlaces.Kill();
	maszPlaceNumbers.Kill();
	mszReference.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The pin szNumber is wired at psPlace on the board's schematic, and is
// on the supply szSupply, empty for none.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitConnector::AddPlace(const char* szNumber, SFloat64Vec2* psPlace, const char* szSupply)
{
	maszPlaceNumbers.Add(szNumber);
	masPlaces.Add(psPlace);
	maszSupplies.Add(szSupply);
}


//////////////////////////////////////////////////////////////////////////
//
// The supply the pin szNumber, which has a place, is on.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitConnector::SetSupply(const char* szNumber, const char* szSupply)
{
	size	uiIndex;

	uiIndex = maszPlaceNumbers.GetIndex(szNumber);
	if (uiIndex != ARRAY_ELEMENT_NOT_FOUND)
	{
		maszSupplies.Get(uiIndex)->Set(szSupply);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The supply the pin szNumber is on, empty if it's on none or there's no
// such pin.
//
//////////////////////////////////////////////////////////////////////////
const char* CCircuitConnector::GetSupply(const char* szNumber)
{
	size	uiIndex;

	uiIndex = maszPlaceNumbers.GetIndex(szNumber);
	return (uiIndex != ARRAY_ELEMENT_NOT_FOUND) ? maszSupplies.GetText(uiIndex) : "";
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
const char* CCircuitConnector::GetReference(void) const { return mszReference.Text(); }
size CCircuitConnector::NumPins(void) const { return muiNumPins; }
size CCircuitConnector::NumPlaces(void) const { return maszPlaceNumbers.NumElements(); }
const char* CCircuitConnector::GetPlaceNumber(size uiIndex) { return maszPlaceNumbers.GetText(uiIndex); }
SFloat64Vec2* CCircuitConnector::GetPlace(size uiIndex) { return masPlaces.Get(uiIndex); }
bool CCircuitConnector::HasPlace(const char* szNumber) { return maszPlaceNumbers.Contains(szNumber); }


//////////////////////////////////////////////////////////////////////////
//
// A <Connector> element with a <ConnectorPin> for each pin.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitConnector::SaveXML(CXMLWriter* pcWriter)
{
	size	i;

	pcWriter->Begin("Connector");
	pcWriter->Attribute("reference", mszReference.Text());
	pcWriter->Attribute("pins", (int64)muiNumPins);
	for (i = 0; i < NumPlaces(); i++)
	{
		pcWriter->Begin("ConnectorPin");
		pcWriter->Attribute("number", GetPlaceNumber(i));
		pcWriter->Attribute("x", GetPlace(i)->x);
		pcWriter->Attribute("y", GetPlace(i)->y);
		if (!StrEmpty(maszSupplies.GetText(i)))
		{
			pcWriter->Attribute("supply", maszSupplies.GetText(i));
		}
		pcWriter->End();
	}
	pcWriter->End();
}


//////////////////////////////////////////////////////////////////////////
//
// It must have been initialised.
//
//////////////////////////////////////////////////////////////////////////
bool CCircuitConnector::LoadXML(CMarkupTag* pcTag)
{
	STagIterator	sIter;
	CMarkupTag*		pcPinTag;
	SFloat64Vec2	sPlace;

	pcPinTag = pcTag->GetTag("ConnectorPin", &sIter);
	while (pcPinTag != NULL)
	{
		if ((pcPinTag->GetStringAttribute("number") == NULL) || !pcPinTag->GetFloat64Attribute("x", &sPlace.x) || !pcPinTag->GetFloat64Attribute("y", &sPlace.y))
		{
			return gcLogger.Error2(__METHOD__, " A [ConnectorPin] of [", mszReference.Text(), "] needs a number, x and y.", NULL);
		}
		AddPlace(pcPinTag->GetStringAttribute("number"), &sPlace, (pcPinTag->GetStringAttribute("supply") != NULL) ? pcPinTag->GetStringAttribute("supply") : "");
		pcPinTag = pcTag->GetNextTag(&sIter);
	}
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void SCircuitSource::Init(void)
{
	szSchematic.Init();
	iMadeWith = 0;
	uiSchematic = 0;
	uiConverted = 0;
	bPinsPlaced = false;
	apcConnectors.Init();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void SCircuitSource::Kill(void)
{
	size				i;
	CCircuitConnector*	pcConnector;

	for (i = 0; i < apcConnectors.NumElements(); i++)
	{
		pcConnector = apcConnectors.GetPtr(i);
		SafeKill(pcConnector);
	}
	apcConnectors.Kill();
	szSchematic.Kill();
}


bool SCircuitSource::IsEmpty(void) { return szSchematic.Empty(); }


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
CCircuitConnector* SCircuitSource::AddConnector(const char* szReference, size uiNumPins)
{
	CCircuitConnector*	pcConnector;

	pcConnector = NewMalloc<CCircuitConnector>();
	pcConnector->Init(szReference, uiNumPins);
	apcConnectors.Add(pcConnector);
	return pcConnector;
}


//////////////////////////////////////////////////////////////////////////
//
// The connector with the reference, or the first uiLength characters of
// szReference.  NULL if there is none.
//
//////////////////////////////////////////////////////////////////////////
CCircuitConnector* SCircuitSource::GetConnector(const char* szReference)
{
	return GetConnector(szReference, strlen(szReference));
}


CCircuitConnector* SCircuitSource::GetConnector(const char* szReference, size uiLength)
{
	size				i;
	CCircuitConnector*	pcConnector;

	for (i = 0; i < apcConnectors.NumElements(); i++)
	{
		pcConnector = apcConnectors.GetPtr(i);
		if ((strlen(pcConnector->GetReference()) == uiLength) && (memcmp(pcConnector->GetReference(), szReference, uiLength) == 0))
		{
			return pcConnector;
		}
	}
	return NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// A <Schematic> element, with the schematic's path relative to the folder of
// szFilename, or in full if it's NULL.
//
//////////////////////////////////////////////////////////////////////////
void SCircuitSource::SaveXML(CXMLWriter* pcWriter, const char* szFilename)
{
	CChars	szPath;
	CChars	szDirectory;
	size	i;

	szPath.Init(szSchematic);
	if (szFilename != NULL)
	{
		GetFileDirectory(&szDirectory, szFilename);
		ChangeFilePath(&szPath, szDirectory.Text(), true);
		szDirectory.Kill();
	}
	pcWriter->Begin("Schematic");
	pcWriter->Attribute("file", szPath.Text());
	pcWriter->Attribute("madeWith", iMadeWith);
	pcWriter->Attribute("contents", (int64)uiSchematic);
	pcWriter->Attribute("converted", (int64)uiConverted);
	pcWriter->Attribute("pinsPlaced", bPinsPlaced);
	for (i = 0; i < apcConnectors.NumElements(); i++)
	{
		apcConnectors.GetPtr(i)->SaveXML(pcWriter);
	}
	pcWriter->End();
	szPath.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The path is as it's written.
//
//////////////////////////////////////////////////////////////////////////
bool SCircuitSource::LoadXML(CMarkupTag* pcTag)
{
	STagIterator	sIter;
	CMarkupTag*		pcConnectorTag;
	int64			iSchematic;
	int64			iConverted;
	int64			iNumPins;

	if (StrEmpty(pcTag->GetStringAttribute("file")) || !pcTag->GetInt32Attribute("madeWith", &iMadeWith) || !pcTag->GetInt64Attribute("contents", &iSchematic) ||
		!pcTag->GetInt64Attribute("converted", &iConverted) || !pcTag->GetBoolAttribute("pinsPlaced", &bPinsPlaced))
	{
		return gcLogger.Error2(__METHOD__, " A [Schematic] needs a file, madeWith, contents, converted and pinsPlaced.", NULL);
	}
	szSchematic.Set(pcTag->GetStringAttribute("file"));
	uiSchematic = (uint64)iSchematic;
	uiConverted = (uint64)iConverted;
	pcConnectorTag = pcTag->GetTag("Connector", &sIter);
	while (pcConnectorTag != NULL)
	{
		if (StrEmpty(pcConnectorTag->GetStringAttribute("reference")) || !pcConnectorTag->GetInt64Attribute("pins", &iNumPins) || (iNumPins < 0))
		{
			return gcLogger.Error2(__METHOD__, " A [Connector] needs a reference and how many pins it has.", NULL);
		}
		if (!AddConnector(pcConnectorTag->GetStringAttribute("reference"), (size)iNumPins)->LoadXML(pcConnectorTag))
		{
			return false;
		}
		pcConnectorTag = pcTag->GetNextTag(&sIter);
	}
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// The circuit's pin that stands for the connector's pin.  NULL if none does:
// it's on a supply, or on nothing.
//
//////////////////////////////////////////////////////////////////////////
CPinView* FindConnectorPin(CCircuitView* pcCircuit, const char* szReference, const char* szNumber)
{
	CArrayTemplatePtr<CPinView>	apcPins;
	CPinView*					pcPin;
	size						i;

	pcPin = NULL;
	apcPins.Init();
	GetCircuitPinViews(pcCircuit, &apcPins);
	for (i = 0; (i < apcPins.NumElements()) && (pcPin == NULL); i++)
	{
		if (apcPins.GetPtr(i)->IsConnectorPin(szReference, szNumber))
		{
			pcPin = apcPins.GetPtr(i);
		}
	}
	apcPins.Kill();
	return pcPin;
}

