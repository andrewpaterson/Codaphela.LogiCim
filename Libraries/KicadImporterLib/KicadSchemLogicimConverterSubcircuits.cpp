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
#include <math.h>
#include "BaseLib/ConstructorCall.h"
#include "BaseLib/StringHelper.h"
#include "BaseLib/Logger.h"
#include "BaseLib/PointerFunctions.h"
#include "LogicimLib/AndGateView.h"
#include "LogicimLib/OrGateView.h"
#include "LogicimLib/BufferView.h"
#include "LogicimLib/Logic74View.h"
#include "LogicimLib/FlipFlopView.h"
#include "LogicimLib/PowerSourceView.h"
#include "LogicimLib/TunnelView.h"
#include "LogicimLib/CircuitTextMarkupParser.h"
#include "LogicimLib/SplitterView.h"
#include "LogicimLib/ValueView.h"
#include "LogicimLib/SubcircuitInstanceView.h"
#include "LogicimLib/TraceAutoConnector.h"
#include "LogicimLib/ComponentShapes.h"
#include "KicadSchemLogicimConverter.h"
#include "KicadSchemBoards.h"
#include "KicadSchemBoardSymbols.h"
#include "KicadSchemLogicimConverterInternal.h"
#include "KicadSchemSupplyNames.h"


//////////////////////////////////////////////////////////////////////////
//
// The circuit pin's name for the connector's pin on the net: the net's
// ("D0") or, on a net that's only the pin's, the connector's pin's
// ("J1-5").  False, and pszName the supply's, on a supply's net.
//
//////////////////////////////////////////////////////////////////////////
static bool GetKicadSchemBoardPinName(CKicadSchemSymbol* pcSymbol, CKicadSchemLibPin* pcPin, CKicadSchemNet* pcNet, CChars* pszName)
{
	if (pcNet->GetNameSource() == KSNNS_Pin)
	{
		pszName->Append(pcSymbol->GetReference());
		pszName->Append('-');
		pszName->Append(pcPin->GetNumber());
		return true;
	}

	pszName->Append((pcNet->GetName()[0] == '/') ? &pcNet->GetName()[1] : pcNet->GetName());
	return !IsKicadSchemPowerNetName(pszName->Text());
}


//////////////////////////////////////////////////////////////////////////
//
// Where the connector's pin is wired, psOuter, and the way it faces out
// of the connector's body, returned.
//
//////////////////////////////////////////////////////////////////////////
ERotation CKicadSchemLogicimConverter::GetBoardPinFacing(CKicadSchemSymbol* pcSymbol, CKicadSchemLibPin* pcPin, SFloat64Vec2* psOuter)
{
	SFloat64Vec2		sInner;
	SFloat64Vec2		sLibrary;
	int					iAngle;

	//The pin points into the connector's body from where it's wired.  Library Y is up, so KiCad's anticlockwise quarter
	//turns step as the directions turning right do on the grid, whose Y is down.
	mpcFile->GetPinPosition(psOuter, pcSymbol, pcPin);
	iAngle = GetKicadSchemQuarterTurns(pcPin->GetAngle());
	sLibrary = *pcPin->GetPosition() + SFloat64Vec2(gaiDirectionX[iAngle], gaiDirectionY[iAngle]) * pcPin->GetLength();
	pcSymbol->GetSheetPosition(&sInner, &sLibrary);
	return GetKicadSchemFacing(&sInner, psOuter);
}


//////////////////////////////////////////////////////////////////////////
//
// The board's record of the connector, with each of its unit's pins'
// numbers and where it's wired on the sheet.  NULL if the sheet isn't a
// board's.
//
//////////////////////////////////////////////////////////////////////////
CKicadSchemBoardConnector* CKicadSchemLogicimConverter::AddBoardConnector(CKicadSchemSymbol* pcSymbol, CKicadSchemLibSymbol* pcLibSymbol)
{
	if (mpcBoard == NULL)
	{
		return NULL;
	}

	return AddKicadSchemBoardConnector(mpcFile, pcSymbol, pcLibSymbol, mpcBoard);
}


//////////////////////////////////////////////////////////////////////////
//
// The circuit's pin for one of the connector's pins (see AddBoardPins),
// made unless another of the connector's pins on the net made it.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLogicimConverter::AddBoardPin(CKicadSchemSymbol* pcSymbol, CKicadSchemLibPin* pcPin, CKicadSchemBoardConnector* pcConnector)
{
	CKicadSchemSubnet*		pcSubnet;
	CKicadSchemNet*			pcNet;
	CChars					szName;
	size					uiItem;

	pcSubnet = mpcNetlist->GetPinSubnet(pcSymbol, pcPin);
	pcNet = (pcSubnet != NULL) ? pcSubnet->GetNet() : NULL;
	if ((pcNet == NULL) || StrEmpty(pcNet->GetName()))
	{
		return;
	}

	szName.Init();
	if (GetKicadSchemBoardPinName(pcSymbol, pcPin, pcNet, &szName))
	{
		uiItem = mcModel.FindBoardPin(szName.Text());
		if (uiItem != ARRAY_ELEMENT_NOT_FOUND)
		{
			JoinBoardPin(pcSymbol, pcPin, pcConnector, uiItem);
		}
		else
		{
			AddBoardPinView(pcSymbol, pcPin, pcConnector, szName.Text());
		}
	}
	else if (pcConnector != NULL)
	{
		pcConnector->SetSupply(pcPin->GetNumber(), szName.Text());
	}
	szName.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The connector's pin on the circuit's pin another of its pins on the
// net made (item uiItem).  It's wired to it if it's on the same part of
// the net; another part is already joined through its tunnels.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLogicimConverter::JoinBoardPin(CKicadSchemSymbol* pcSymbol, CKicadSchemLibPin* pcPin, CKicadSchemBoardConnector* pcConnector, size uiItem)
{
	CPinView*	pcPinView;
	size		uiTerminal;

	pcPinView = (CPinView*)mcModel.GetItem(uiItem)->pcView;
	if (pcConnector != NULL)
	{
		pcConnector->AddPin(pcPin->GetNumber(), pcPinView);
		pcPinView->AddConnectorPin(pcConnector->GetReference(), pcPin->GetNumber());
	}
	uiTerminal = mcModel.FindPortTerminal(pcPinView->GetPortView((size)0));
	if ((uiTerminal != ARRAY_ELEMENT_NOT_FOUND) && (mcModel.GetTerminal(uiTerminal)->pcSubnet == mpcNetlist->GetPinSubnet(pcSymbol, pcPin)))
	{
		AddPinTerminal(pcSymbol, pcPin, pcPinView->GetPortView((size)0), uiItem);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// A circuit pin named szName for the connector's pin: where the
// connector's is, facing out of its body, and shown on that side of an
// instance in the order of the pin numbers.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLogicimConverter::AddBoardPinView(CKicadSchemSymbol* pcSymbol, CKicadSchemLibPin* pcPin, CKicadSchemBoardConnector* pcConnector, const char* szName)
{
	CPinView*		pcPinView;
	SFloat64Vec2	sOuter;
	ERotation		eRotation;
	size			uiItem;

	eRotation = GetBoardPinFacing(pcSymbol, pcPin, &sOuter);
	pcPinView = NewMalloc<CPinView>();
	pcPinView->Init(0, 0, eRotation, szName, "LVC", false, 1, RADIX_Binary, mpcFonts);
	pcPinView->SetSubcircuitAppearance(RotationToPinAlignment(eRotation), PAN_Negative, atoi(pcPin->GetNumber()), false, false);
	//Placed as a part is (its port is its position), so a label KiCad has on the connector's pin is attached to it.
	uiItem = mcModel.AddItem(pcPinView, KSLIK_BoardPin, &sOuter, NULL, pcSymbol);
	msCounts.uiBoardPins++;
	if (pcConnector != NULL)
	{
		pcConnector->AddPin(pcPin->GetNumber(), pcPinView);
		pcPinView->AddConnectorPin(pcConnector->GetReference(), pcPin->GetNumber());
	}
	AddPinTerminal(pcSymbol, pcPin, pcPinView->GetPortView((size)0), uiItem);
}


//////////////////////////////////////////////////////////////////////////
//
// A connector (a board's edge connector, "J1") is how the sheet joins the
// rest of the computer, so each of its pins on a net is a pin of the
// circuit, as a subcircuit: named as its net ("D0") or, on a net that's
// only the pin's, as the connector's pin ("J1-5").  A pin on a supply's
// net (see IsKicadSchemPowerNetName) is left out: the supplies are
// already there.  Another of the connector's pins on the same part of the
// net (the same subnet) is wired to the same pin; one on another part of
// it isn't, as that part is joined to the rest by its labels' tunnels.
//
// The circuit's pin is where the connector's is, facing out away from
// the connector's body, and is shown on that side of an instance, in the
// order of the connector's pin numbers.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemLogicimConverter::AddBoardPins(CKicadSchemSymbol* pcSymbol, CKicadSchemLibSymbol* pcLibSymbol)
{
	size						i;
	CKicadSchemLibPin*			pcPin;
	CKicadSchemBoardConnector*	pcConnector;

	if (!IsKicadSchemConnector(pcSymbol))
	{
		return false;
	}

	pcConnector = AddBoardConnector(pcSymbol, pcLibSymbol);
	for (i = 0; i < pcLibSymbol->NumPins(); i++)
	{
		pcPin = pcLibSymbol->GetPin(i);
		if (pcSymbol->IsUnitPin(pcPin) && (pcPin->GetType() != KSPT_NoConnect))
		{
			AddBoardPin(pcSymbol, pcPin, pcConnector);
		}
	}
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// An instance of the subcircuit for the symbol, named as its reference
// with its value, turned as KiCad turns the symbol (a mirrored symbol
// isn't mirrored), and its item, puiItem.
//
//////////////////////////////////////////////////////////////////////////
CSubcircuitInstanceView* CKicadSchemLogicimConverter::AddSubcircuitInstance(CKicadSchemSymbol* pcSymbol, CCircuitView* pcSubcircuit, size* puiItem)
{
	CSubcircuitInstanceView*	pcInstance;
	const char*					szValue;

	szValue = pcSymbol->GetValue();
	pcInstance = NewMalloc<CSubcircuitInstanceView>();
	pcInstance->Init(0, 0, GetKicadSchemRotation(ROT_East, pcSymbol->GetAngle()), pcSymbol->GetReference(), (szValue != NULL) ? szValue : "", pcSubcircuit, mpcFonts, KICAD_SCHEM_LOGICIM_PIN_SPACING);
	mpcCircuits->SetInstanceFile(pcInstance, mcModel.GetCircuit());
	*puiItem = mcModel.AddItem(pcInstance, KSLIK_Subcircuit, pcSymbol->GetPosition(), NULL, pcSymbol);
	return pcInstance;
}


//////////////////////////////////////////////////////////////////////////
//
// An instance of the placeholder subcircuit for the symbol's unit.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemLogicimConverter::AddPlaceholder(CKicadSchemSymbol* pcSymbol, CKicadSchemLibSymbol* pcLibSymbol)
{
	CCircuitView*							pcPlaceholder;
	CArrayTemplatePtr<CKicadSchemLibPin>	apcPins;
	CArrayChars								aszNames;
	CSubcircuitInstanceView*				pcInstance;
	SSubcircuitPinView*						psPin;
	size									uiItem;
	size									i;

	pcPlaceholder = GetPlaceholderCircuit(pcSymbol, pcLibSymbol);
	if (pcPlaceholder == NULL)
	{
		return false;
	}

	pcInstance = AddSubcircuitInstance(pcSymbol, pcPlaceholder, &uiItem);

	apcPins.Init();
	aszNames.Init();
	GetPlaceholderPins(pcSymbol, pcLibSymbol, &apcPins, &aszNames);
	for (i = 0; i < apcPins.NumElements(); i++)
	{
		psPin = pcInstance->GetPin(aszNames.GetText(i));
		if (psPin != NULL)
		{
			AddPinTerminal(pcSymbol, apcPins.GetPtr(i), psPin->pcPortView, uiItem);
		}
	}
	aszNames.Kill();
	apcPins.Kill();
	msCounts.uiPlaceholders++;
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// Where the library symbol's pin i of papcPins (its shown pins) goes on an
// instance's sides: the side it's on, returned in peAlignment, and the
// returned weight, its order along that side: down the left and right
// sides (library Y is up) and right to left along the top and bottom.
//
//////////////////////////////////////////////////////////////////////////
static int32 GetKicadSchemLibPinPlace(CArrayTemplatePtr<CKicadSchemLibPin>* papcPins, size i, EPinAlignment* peAlignment)
{
	size				j;
	CKicadSchemLibPin*	pcPin;
	CKicadSchemLibPin*	pcOther;
	int					iAngle;
	int					iOtherAngle;
	int32				iWeight;
	bool				bBefore;

	//A pin points into the body, so it faces out the other way: a pin pointing right (0) is on the left.
	pcPin = papcPins->GetPtr(i);
	iAngle = GetKicadSchemQuarterTurns(pcPin->GetAngle());
	*peAlignment = RotationToPinAlignment(OppositeRotation(GetKicadSchemRotation(ROT_East, pcPin->GetAngle())));

	iWeight = 0;
	for (j = 0; j < papcPins->NumElements(); j++)
	{
		pcOther = papcPins->GetPtr(j);
		iOtherAngle = GetKicadSchemQuarterTurns(pcOther->GetAngle());
		if ((j == i) || (iOtherAngle != iAngle))
		{
			continue;
		}
		if ((iAngle == 0) || (iAngle == 2))
		{
			bBefore = (pcOther->GetPosition()->y > pcPin->GetPosition()->y) || ((pcOther->GetPosition()->y == pcPin->GetPosition()->y) && (j < i));
		}
		else
		{
			bBefore = (pcOther->GetPosition()->x > pcPin->GetPosition()->x) || ((pcOther->GetPosition()->x == pcPin->GetPosition()->x) && (j < i));
		}
		if (bBefore)
		{
			iWeight++;
		}
	}
	return iWeight;
}


//////////////////////////////////////////////////////////////////////////
//
// The sheet's schematic with its directory if the sheet is a board's
// (the importer's, see SetBoards), its file's name alone if not.
//
//////////////////////////////////////////////////////////////////////////
const char* CKicadSchemLogicimConverter::GetSchematicPath(void)
{
	return (mpcBoard != NULL) ? mpcBoard->GetSchematic() : mpcFile->GetFileName();
}


//////////////////////////////////////////////////////////////////////////
//
// A field of a board's symbol (KICAD_SCHEM_BOARD_SCHEMATIC_PROPERTY): the
// symbol's own as it's drawn, or else that of the schematic's copy of its
// library symbol, pcLibSymbol, or else that of the symbol in its library,
// which the board source finds.  Only fields are the library's: the
// symbol's pins are those the schematic was drawn with.  NULL if none has
// it, or has it empty.
//
//////////////////////////////////////////////////////////////////////////
const char* CKicadSchemLogicimConverter::GetBoardField(CKicadSchemSymbol* pcSymbol, CKicadSchemLibSymbol* pcLibSymbol, const char* szName)
{
	const char*				szValue;
	CKicadSchemLibSymbol*	pcLibrarySymbol;

	szValue = GetKicadSchemField(pcSymbol, pcLibSymbol, szName);
	if ((szValue == NULL) && (mpcBoardSource != NULL))
	{
		pcLibrarySymbol = mpcBoardSource->GetLibrarySymbol(pcSymbol->GetLibId(), GetSchematicPath());
		if (pcLibrarySymbol != NULL)
		{
			szValue = GetKicadSchemField(NULL, pcLibrarySymbol, szName);
		}
	}
	return szValue;
}


//////////////////////////////////////////////////////////////////////////
//
// Tells the board source that the symbol isn't whole in what's
// made (see EKicadSchemBoardFault).
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLogicimConverter::AddBoardFault(CKicadSchemSymbol* pcSymbol, EKicadSchemBoardFault eFault, const char* szDetail)
{
	mpcBoardSource->AddFault(eFault, GetSchematicPath(), pcSymbol->GetReference(), pcSymbol->GetLibId(), szDetail);
}


//////////////////////////////////////////////////////////////////////////
//
// Tells the board source, if there is one, that the chip's family has no
// timings, so it has LVC's.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLogicimConverter::AddFamilyFault(SKicadSchemLogicPart* psPart)
{
	if (mpcBoardSource != NULL)
	{
		AddBoardFault(psPart->pcSymbol, KSBF_NoTimings, psPart->szUnknownFamily.Empty() ? "no family in its name" : psPart->szUnknownFamily.Text());
	}
}


//////////////////////////////////////////////////////////////////////////
//
// A board drawn as a symbol (one with a Schematic property, see
// GetBoardField): an instance of the board's circuit, made
// from its own schematic by the board source.  The symbol's pins are
// joined to the circuit's pins of the board's connector pins they stand
// for (see CKicadSchemBoard::NumberPins and JoinBoardPins), by the
// symbol's Pinout field if it has one, found as Schematic is; if the
// board's pins can't be numbered for the symbol, none is joined.  False,
// to make it a placeholder, if there's no board source, the board can't
// be made or it has no connector.  The board source is told of each that
// isn't whole, and why (AddBoardFault).
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemLogicimConverter::AddBoard(CKicadSchemSymbol* pcSymbol, CKicadSchemLibSymbol* pcLibSymbol)
{
	const char*								szSchematic;
	const char*								szPinout;
	const char*								szNotFound;
	CKicadSchemBoard*						pcBoard;
	CArrayTemplatePtr<CKicadSchemLibPin>	apcPins;
	CArrayChars								aszNames;
	CSubcircuitInstanceView*				pcInstance;
	size									uiItem;
	size									uiNumPins;
	EKicadSchemBoardFault					eFault;
	CChars									szDetail;

	if (mpcBoardSource == NULL)
	{
		return false;
	}
	szSchematic = GetBoardField(pcSymbol, pcLibSymbol, KICAD_SCHEM_BOARD_SCHEMATIC_PROPERTY);
	if (szSchematic == NULL)
	{
		//Not a board, unless it's one by its reference: then one that should have named its schematic.
		if (IsKicadSchemBoardReference(pcSymbol->GetReference()))
		{
			mpcBoardSource->GetLibrarySymbol(pcSymbol->GetLibId(), GetSchematicPath(), &szNotFound);
			AddBoardFault(pcSymbol, (szNotFound != NULL) ? KSBF_NoLibrary : KSBF_NoSchematic, szNotFound);
		}
		return false;
	}
	pcBoard = mpcBoardSource->GetBoard(szSchematic, GetSchematicPath(), &eFault);
	if (pcBoard == NULL)
	{
		AddBoardFault(pcSymbol, eFault, szSchematic);
		return gcLogger.Error2(__METHOD__, " Board [", pcSymbol->GetReference(), "]'s schematic [", szSchematic, "] couldn't be made, it's a placeholder.", NULL);
	}

	if (pcBoard->NumConnectors() == 0)
	{
		AddBoardFault(pcSymbol, KSBF_NoConnector, szSchematic);
		return gcLogger.Error2(__METHOD__, " Board [", pcSymbol->GetReference(), "]'s schematic [", szSchematic, "] has no connector, it's a placeholder.", NULL);
	}

	//The symbol has a pin for each of the board's, shown or not: the ones the board leaves unconnected are mostly hidden.
	apcPins.Init();
	aszNames.Init();
	GetPlaceholderPins(pcSymbol, pcLibSymbol, &apcPins, &aszNames);
	uiNumPins = pcSymbol->NumUnitPins(pcLibSymbol);
	szPinout = GetBoardField(pcSymbol, pcLibSymbol, KICAD_SCHEM_BOARD_PINOUT_PROPERTY);
	if (pcBoard->NumberPins(uiNumPins, szPinout))
	{
		if (!pcBoard->IsLaidOut())
		{
			LayOutBoardPins(&apcPins, pcBoard);
			pcBoard->SetLaidOut();
		}
		pcInstance = AddSubcircuitInstance(pcSymbol, pcBoard->GetCircuit(), &uiItem);
		AddHiddenJoinedPins(pcSymbol, pcLibSymbol, &apcPins);
		JoinBoardPins(pcSymbol, &apcPins, pcBoard, pcInstance, uiItem);
	}
	else
	{
		AddSubcircuitInstance(pcSymbol, pcBoard->GetCircuit(), &uiItem);

		//What didn't fit: "the symbol's 34 pins, the board's J1 9, J2 9, J3 8, J4 8", after the field if it has one.
		szDetail.Init();
		if (szPinout != NULL)
		{
			szDetail.Append('[');
			szDetail.Append(szPinout);
			szDetail.Append("], ");
		}
		szDetail.Append("the symbol's ");
		szDetail.Append(uiNumPins);
		szDetail.Append(" pins, the board's ");
		pcBoard->GetConnectorsText(&szDetail);
		AddBoardFault(pcSymbol, (szPinout != NULL) ? KSBF_Pinout : KSBF_NotNumbered, szDetail.Text());
		szDetail.Kill();
		gcLogger.Error2(__METHOD__, " Board [", pcSymbol->GetReference(), "]'s schematic [", szSchematic, "]'s connectors' pins can't be numbered as the symbol's, none of its pins is joined.", NULL);
	}
	msCounts.uiBoards++;
	aszNames.Kill();
	apcPins.Kill();
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// Adds the unit's hidden pins that something is joined to: KiCad joins what
// is drawn at a hidden pin as it does at a shown one.
//
//////////////////////////////////////////////////////////////////////////
//noinspection NearDuplicate: what is alike is going through a unit's pins.
void CKicadSchemLogicimConverter::AddHiddenJoinedPins(CKicadSchemSymbol* pcSymbol, CKicadSchemLibSymbol* pcLibSymbol, CArrayTemplatePtr<CKicadSchemLibPin>* papcPins)
{
	CKicadSchemLibPin*	pcPin;
	size				i;

	for (i = 0; i < pcLibSymbol->NumPins(); i++)
	{
		pcPin = pcLibSymbol->GetPin(i);
		if (pcSymbol->IsUnitPin(pcPin) && pcPin->IsHidden() && IsPinJoined(pcSymbol, pcPin))
		{
			papcPins->Add(pcPin);
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The symbol's pins joined to the instance's pins for the circuit's pins
// of the board's connector pins they stand for, as the board's pins are
// numbered (CKicadSchemBoard::GetSymbolPin).  A pin on a supply or on
// nothing on the board has no circuit pin and isn't joined, but see
// AddBoardSupply, and two of the symbol's pins on one circuit pin (one net
// on the board) are joined to it once.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLogicimConverter::JoinBoardPins(CKicadSchemSymbol* pcSymbol, CArrayTemplatePtr<CKicadSchemLibPin>* papcPins, CKicadSchemBoard* pcBoard, CSubcircuitInstanceView* pcInstance, size uiItem)
{
	CArrayTemplatePtr<CPortView>	apcJoined;
	SSubcircuitPinView*				psPin;
	CPinView*						pcPinView;
	size							i;

	apcJoined.Init();
	for (i = 0; i < papcPins->NumElements(); i++)
	{
		pcPinView = pcBoard->GetSymbolPin(papcPins->GetPtr(i)->GetNumber());
		psPin = (pcPinView != NULL) ? pcInstance->GetPin(pcPinView) : NULL;
		if ((psPin != NULL) && (apcJoined.Find(psPin->pcPortView) == ARRAY_ELEMENT_NOT_FOUND))
		{
			apcJoined.Add(psPin->pcPortView);
			AddPinTerminal(pcSymbol, papcPins->GetPtr(i), psPin->pcPortView, uiItem);
		}
		else if (pcPinView == NULL)
		{
			AddBoardSupply(pcSymbol, papcPins->GetPtr(i), pcBoard);
		}
	}
	apcJoined.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The supply that the board has on the symbol's pin, beside it, where the
// schematic has a signal there: a socket's Present, which the board in it
// ties to 3.3V.  The supplies are already on a supply's own net, and a net
// whose name says a voltage, "5V_{7}", is a supply that the host gives the
// board: one from the board would hide that the host doesn't.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLogicimConverter::AddBoardSupply(CKicadSchemSymbol* pcSymbol, CKicadSchemLibPin* pcPin, CKicadSchemBoard* pcBoard)
{
	CKicadSchemBoardConnector*	pcConnector;
	CKicadSchemSubnet*			pcSubnet;
	CComponentView*				pcView;
	const char*					szNumber;
	const char*					szSupply;
	const char*					szNet;
	SFloat64Vec2				sPosition;
	int							iFacing;
	size						uiItem;

	pcConnector = pcBoard->GetSymbolConnector(pcPin->GetNumber(), &szNumber);
	pcSubnet = mpcNetlist->GetPinSubnet(pcSymbol, pcPin);
	if ((pcConnector == NULL) || (pcSubnet == NULL) || (pcSubnet->GetNet() == NULL))
	{
		return;
	}
	szSupply = pcConnector->GetSupply(szNumber);
	szNet = pcSubnet->GetNet()->GetName();
	if (!IsKicadSchemSupplyLabel(szSupply) || (GetKicadSchemSupplyLabelVoltage(szSupply) < 0.0f) || StrEmpty(szNet) ||
		(pcSubnet->GetNet()->GetNameSource() == KSNNS_Pin) || HasKicadSchemVoltage(szNet) || IsKicadSchemPowerNetName((szNet[0] == '/') ? &szNet[1] : szNet))
	{
		return;
	}

	//The directions turn right from East, and KiCad's angles left.
	iFacing = (GetBoardPinFacing(pcSymbol, pcPin, &sPosition) - ROT_East) & 3;
	sPosition = sPosition + SFloat64Vec2(gaiDirectionX[iFacing], gaiDirectionY[iFacing]) * (KICAD_SCHEM_LOGICIM_GRID * 2);
	pcView = NewSupply(szSupply, GetKicadSchemSupplyLabelVoltage(szSupply), ((4 - iFacing) & 3) * 90.0, ROT_West, ROT_West);
	//Placed as a part is, so it's kept where it's all there is on a label (see RemoveUnconnectedItems).
	uiItem = mcModel.AddItem(pcView, KSLIK_Supply, &sPosition, NULL, NULL);
	mcModel.AddTerminal(pcSubnet, &sPosition, pcView->GetPortView((size)0), uiItem);
	msCounts.uiPowers++;
}


//////////////////////////////////////////////////////////////////////////
//
// Shows the circuit pin on an instance's side eAlignment, iWeight along
// it, inverted and clocked as KiCad draws the library symbol's pin.
//
//////////////////////////////////////////////////////////////////////////
static void SetKicadSchemPinAppearance(CPinView* pcPinView, CKicadSchemLibPin* pcPin, EPinAlignment eAlignment, int32 iWeight)
{
	pcPinView->SetSubcircuitAppearance(eAlignment, PAN_Negative, iWeight, strstr(pcPin->GetGraphicStyle(), "inverted") != NULL, strstr(pcPin->GetGraphicStyle(), "clock") != NULL);
}


//////////////////////////////////////////////////////////////////////////
//
// The placeholder's name: the library symbol's, without its library, and
// the unit's letter if it has more than one.
//
//////////////////////////////////////////////////////////////////////////
static void GetKicadSchemPlaceholderName(CKicadSchemSymbol* pcSymbol, CKicadSchemLibSymbol* pcLibSymbol, CChars* pszTypeName)
{
	const char*	szLibName;
	const char*	szColon;

	szLibName = pcLibSymbol->GetName();
	szColon = strrchr(szLibName, ':');
	pszTypeName->Init((szColon != NULL) ? szColon + 1 : szLibName);
	if (pcLibSymbol->NumUnits() > 1)
	{
		pszTypeName->Append('_');
		pszTypeName->Append((char)('A' + pcSymbol->GetUnit() - 1));
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Where each pin of a symbol or a sheet is along its side, as KiCad draws
// it: in pitches (the smallest step between two of its pins) from the top
// of the left and right sides, and from the right of the top and bottom
// sides, so pins level with each other on the left and right are at the
// same position.  paiPositions gets each pin's and paiSidePositions how
// many positions each side (left, right, top and bottom) has, 0 for a
// side without pins.
//
//////////////////////////////////////////////////////////////////////////
void GetKicadSchemPinPositions(CArrayKicadSchemPinPlace* pasPlaces, CArrayInt* paiPositions, int32* paiSidePositions)
{
	size					i;
	size					j;
	SKicadSchemPinPlace*	psPlace;
	SKicadSchemPinPlace*	psOther;
	float64					fAlong;
	float64					fPitch;
	float64					fStep;
	float64					afFirst[2];
	float64					afLast[2];
	bool					abAny[2];
	int						iAxis;
	int32					iPosition;
	int						iSide;

	//The pitch: the smallest step between two pins along the same axis.
	fPitch = 0;
	for (i = 0; i < pasPlaces->NumElements(); i++)
	{
		psPlace = pasPlaces->Get(i);
		for (j = i + 1; j < pasPlaces->NumElements(); j++)
		{
			psOther = pasPlaces->Get(j);
			fStep = fabs(psPlace->sPosition.y - psOther->sPosition.y);
			if ((fStep > 0.01) && ((fPitch == 0) || (fStep < fPitch)))
			{
				fPitch = fStep;
			}
			fStep = fabs(psPlace->sPosition.x - psOther->sPosition.x);
			if ((fStep > 0.01) && ((fPitch == 0) || (fStep < fPitch)))
			{
				fPitch = fStep;
			}
		}
	}
	if (fPitch == 0)
	{
		fPitch = KICAD_SCHEM_LOGICIM_GRID;
	}

	//Left and right pins run down from the highest (Y is up); top and bottom pins right to left from the rightmost.
	for (iAxis = 0; iAxis < 2; iAxis++)
	{
		abAny[iAxis] = false;
		afFirst[iAxis] = 0;
		afLast[iAxis] = 0;
	}
	for (i = 0; i < pasPlaces->NumElements(); i++)
	{
		psPlace = pasPlaces->Get(i);
		iAxis = ((psPlace->eAlignment == PA_Left) || (psPlace->eAlignment == PA_Right)) ? 0 : 1;
		fAlong = (iAxis == 0) ? psPlace->sPosition.y : psPlace->sPosition.x;
		if (!abAny[iAxis] || (fAlong > afFirst[iAxis]))
		{
			afFirst[iAxis] = fAlong;
		}
		if (!abAny[iAxis] || (fAlong < afLast[iAxis]))
		{
			afLast[iAxis] = fAlong;
		}
		abAny[iAxis] = true;
	}

	for (iSide = 0; iSide < 4; iSide++)
	{
		paiSidePositions[iSide] = 0;
	}
	for (i = 0; i < pasPlaces->NumElements(); i++)
	{
		psPlace = pasPlaces->Get(i);
		iAxis = ((psPlace->eAlignment == PA_Left) || (psPlace->eAlignment == PA_Right)) ? 0 : 1;
		fAlong = (iAxis == 0) ? psPlace->sPosition.y : psPlace->sPosition.x;
		iPosition = (int32)floor((afFirst[iAxis] - fAlong) / fPitch + 0.5);
		paiPositions->Add(iPosition);
		if ((psPlace->eAlignment >= PA_Left) && (psPlace->eAlignment <= PA_Bottom))
		{
			paiSidePositions[psPlace->eAlignment - PA_Left] = (int32)floor((afFirst[iAxis] - afLast[iAxis]) / fPitch + 0.5) + 1;
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The library symbol's pins' (papcPins, its shown pins) positions along
// its sides (see GetKicadSchemPinPositions).
//
//////////////////////////////////////////////////////////////////////////
static void GetKicadSchemLibPinPositions(CArrayTemplatePtr<CKicadSchemLibPin>* papcPins, CArrayInt* paiPositions, int32* paiSidePositions)
{
	CArrayKicadSchemPinPlace	asPlaces;
	SKicadSchemPinPlace*		psPlace;
	size						i;

	asPlaces.Init();
	for (i = 0; i < papcPins->NumElements(); i++)
	{
		psPlace = asPlaces.Add();
		psPlace->sPosition = *papcPins->GetPtr(i)->GetPosition();
		GetKicadSchemLibPinPlace(papcPins, i, &psPlace->eAlignment);
	}
	GetKicadSchemPinPositions(&asPlaces, paiPositions, paiSidePositions);
	asPlaces.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Shows the board's circuit pins on an instance as the symbol shows its
// pins: on the same sides, inverted and clocked as they are, and where
// they are along them (see CCircuitView::SetPinPositions and
// GetKicadSchemLibPinPositions).  A symbol pin with no circuit pin (on a
// supply, or on nothing on the board) leaves a gap, as does a space the
// symbol has between its pins, and pins level on the symbol are level on
// the instance.
//
// A circuit pin that isn't one of the symbol's (a pin of another
// connector) stays as its own connector placed it, and the symbol's pins
// on its side are only kept in the symbol's order, as there could be two
// pins at a position.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLogicimConverter::LayOutBoardPins(CArrayTemplatePtr<CKicadSchemLibPin>* papcPins, CKicadSchemBoard* pcBoard)
{
	CCircuitView*				pcCircuit;
	size						i;
	CKicadSchemLibPin*			pcPin;
	CPinView*					pcPinView;
	EPinAlignment				eAlignment;
	int32						iWeight;
	CArrayTemplatePtr<CPinView>	apcConnectorPins;
	CArrayTemplatePtr<CPinView>	apcLaidOut;
	CArrayTemplatePtr<CPinView>	apcCircuitPins;
	CArrayInt					aiPositions;
	int32						aiSidePositions[4];
	bool						abOther[4];
	int							iSide;

	pcCircuit = pcBoard->GetCircuit();
	apcConnectorPins.Init();
	for (i = 0; i < papcPins->NumElements(); i++)
	{
		pcPinView = pcBoard->GetSymbolPin(papcPins->GetPtr(i)->GetNumber());
		if (pcPinView != NULL)
		{
			apcConnectorPins.Add(pcPinView);
		}
	}
	for (iSide = 0; iSide < 4; iSide++)
	{
		abOther[iSide] = false;
	}
	apcCircuitPins.Init();
	GetCircuitPinViews(pcCircuit, &apcCircuitPins);
	for (i = 0; i < apcCircuitPins.NumElements(); i++)
	{
		pcPinView = apcCircuitPins.GetPtr(i);
		eAlignment = pcPinView->GetAlignment();
		if ((eAlignment >= PA_Left) && (eAlignment <= PA_Bottom) && (apcConnectorPins.Find(pcPinView) == ARRAY_ELEMENT_NOT_FOUND))
		{
			abOther[eAlignment - PA_Left] = true;
		}
	}
	apcCircuitPins.Kill();
	apcConnectorPins.Kill();

	aiPositions.Init();
	GetKicadSchemLibPinPositions(papcPins, &aiPositions, aiSidePositions);
	apcLaidOut.Init();
	for (i = 0; i < papcPins->NumElements(); i++)
	{
		pcPin = papcPins->GetPtr(i);
		pcPinView = pcBoard->GetSymbolPin(pcPin->GetNumber());
		if ((pcPinView == NULL) || (apcLaidOut.Find(pcPinView) != ARRAY_ELEMENT_NOT_FOUND))
		{
			continue;
		}
		apcLaidOut.Add(pcPinView);
		iWeight = GetKicadSchemLibPinPlace(papcPins, i, &eAlignment);
		if ((eAlignment >= PA_Left) && (eAlignment <= PA_Bottom) && !abOther[eAlignment - PA_Left])
		{
			iWeight = aiPositions.GetValue(i);
		}
		SetKicadSchemPinAppearance(pcPinView, pcPin, eAlignment, iWeight);
	}
	apcLaidOut.Kill();
	aiPositions.Kill();

	for (iSide = 0; iSide < 4; iSide++)
	{
		pcCircuit->SetPinPositions((EPinAlignment)(PA_Left + iSide), abOther[iSide] ? 0 : aiSidePositions[iSide]);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The placeholder for the library symbol's unit, made the first time
// (see GetKicadSchemPlaceholderName).  Its pins are on the sides the
// library symbol's are, in the same order along them.
//
//////////////////////////////////////////////////////////////////////////
CCircuitView* CKicadSchemLogicimConverter::GetPlaceholderCircuit(CKicadSchemSymbol* pcSymbol, CKicadSchemLibSymbol* pcLibSymbol)
{
	CChars									szTypeName;
	SProjectFile*							psFile;
	CCircuitView*							pcPlaceholder;
	CArrayTemplatePtr<CKicadSchemLibPin>	apcPins;
	CArrayChars								aszNames;
	size									i;
	CKicadSchemLibPin*						pcPin;
	EPinAlignment							eAlignment;
	int32									iWeight;
	CPinView*								pcPinView;
	SInt32Bounds							sBox;

	GetKicadSchemPlaceholderName(pcSymbol, pcLibSymbol, &szTypeName);
	psFile = mcModel.GetCircuit()->GetFile();
	pcPlaceholder = mpcCircuits->Get(psFile, szTypeName.Text());
	if (pcPlaceholder != NULL)
	{
		szTypeName.Kill();
		return pcPlaceholder;
	}
	pcPlaceholder = mpcCircuits->Add(szTypeName.Text(), psFile);
	szTypeName.Kill();
	if (pcPlaceholder == NULL)
	{
		return NULL;
	}

	apcPins.Init();
	aszNames.Init();
	GetPlaceholderPins(pcSymbol, pcLibSymbol, &apcPins, &aszNames);
	sBox.Init(SInt32Vec2(-2, -1), SInt32Vec2(0, 1));
	for (i = 0; i < apcPins.NumElements(); i++)
	{
		pcPin = apcPins.GetPtr(i);
		iWeight = GetKicadSchemLibPinPlace(&apcPins, i, &eAlignment);
		pcPinView = NewMalloc<CPinView>();
		pcPinView->Init(0, (int32)(3 * i), ROT_East, aszNames.GetText(i), "LVC", false, 1, RADIX_Hexadecimal, &sBox);
		SetKicadSchemPinAppearance(pcPinView, pcPin, eAlignment, iWeight);
		pcPlaceholder->Add(pcPinView);
	}
	aszNames.Kill();
	apcPins.Kill();
	return pcPlaceholder;
}


//////////////////////////////////////////////////////////////////////////
//
// The unit's shown pins and the names their placeholder pins have: the
// pin's name, or its number if it has none, made unique by its number.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLogicimConverter::GetPlaceholderPins(CKicadSchemSymbol* pcSymbol, CKicadSchemLibSymbol* pcLibSymbol, CArrayTemplatePtr<CKicadSchemLibPin>* papcPins, CArrayChars* paszNames)
{
	size				i;
	CKicadSchemLibPin*	pcPin;
	CChars				szName;
	const char*				szPinName;

	for (i = 0; i < pcLibSymbol->NumPins(); i++)
	{
		pcPin = pcLibSymbol->GetPin(i);
		if (!pcSymbol->IsUnitPin(pcPin) || pcPin->IsHidden())
		{
			continue;
		}
		szPinName = pcPin->GetName();
		if (StrEmpty(szPinName) || (StringCompare(szPinName, "~") == 0))
		{
			szName.Init(pcPin->GetNumber());
		}
		else
		{
			szName.Init(szPinName);
		}
		if (paszNames->Contains(szName.Text()))
		{
			szName.Append('_');
			szName.Append(pcPin->GetNumber());
		}
		papcPins->Add(pcPin);
		paszNames->Add(szName.Text());
		szName.Kill();
	}
}
