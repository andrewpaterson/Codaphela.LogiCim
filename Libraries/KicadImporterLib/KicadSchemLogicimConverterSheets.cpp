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
#include "BaseLib/ConstructorCall.h"
#include "BaseLib/StringHelper.h"
#include "BaseLib/Logger.h"
#include "BaseLib/PointerFunctions.h"
#include "LogicimLib/ValueView.h"
#include "LogicimLib/SubcircuitInstanceView.h"
#include "KicadSchemLogicimConverter.h"
#include "KicadSchemBoards.h"
#include "KicadSchemLogicimConverterInternal.h"
#include "KicadSchemSupplyNames.h"


//////////////////////////////////////////////////////////////////////////
//
// How a sheet's wire on the subnet is joined to another schematic's: by
// the pins of the sheets drawn on this one, that are drawn, and if this is
// itself a sheet, by its hierarchical labels.  How many there are of both.
//
//////////////////////////////////////////////////////////////////////////
size CKicadSchemLogicimConverter::NumSheetJoins(CKicadSchemSubnet* pcSubnet)
{
	size	i;
	size	uiJoins;

	uiJoins = DrawsSheets() ? pcSubnet->NumSheetPins() : 0;
	for (i = 0; IsSheet() && (i < pcSubnet->NumLabels()); i++)
	{
		if (pcSubnet->GetLabel(i)->GetType() == KSLT_Hierarchical)
		{
			uiJoins++;
		}
	}
	return uiJoins;
}


//////////////////////////////////////////////////////////////////////////
//
// Whether another schematic drives the subnet: a sheet drawn here with an
// output pin on it, or the schematic this sheet is drawn on by an input
// label.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemLogicimConverter::IsSheetDriven(CKicadSchemSubnet* pcSubnet)
{
	size	i;

	for (i = 0; DrawsSheets() && (i < pcSubnet->NumSheetPins()); i++)
	{
		if (pcSubnet->GetSheetPin(i)->pcPin->GetShape() == KSLS_Output)
		{
			return true;
		}
	}
	for (i = 0; IsSheet() && (i < pcSubnet->NumLabels()); i++)
	{
		if ((pcSubnet->GetLabel(i)->GetType() == KSLT_Hierarchical) && (pcSubnet->GetLabel(i)->GetShape() == KSLS_Input))
		{
			return true;
		}
	}
	return false;
}


//////////////////////////////////////////////////////////////////////////
//
// Whether the sheets drawn on the schematic are made: there's a board
// source to make them, and a board they're drawn on.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemLogicimConverter::DrawsSheets(void)
{
	return (mpcBoardSource != NULL) && (mpcBoard != NULL);
}


//////////////////////////////////////////////////////////////////////////
//
// Whether what's converted is a sheet drawn on another schematic.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemLogicimConverter::IsSheet(void)
{
	return (mpcBoard != NULL) && mpcBoard->IsSheet();
}


//////////////////////////////////////////////////////////////////////////
//
// A sheet drawn on another schematic is joined to it by its hierarchical
// labels, so each name of them is a pin of the circuit: where its first
// label is, facing the wire.  Another label of the name on the same part
// of the net is wired to the same pin; one on another part is joined by
// its tunnel (as a board's pins are, see AddBoardPins).  A supply's label
// has no pin, as the supplies are already there, nor has a bus's.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLogicimConverter::AddSheetLabels(void)
{
	size				i;
	CKicadSchemLabel*	pcLabel;
	CKicadSchemSubnet*	pcSubnet;
	CPinView*			pcPinView;
	size				uiItem;
	size				uiTerminal;

	for (i = 0; IsSheet() && (i < mpcFile->NumLabels()); i++)
	{
		pcLabel = mpcFile->GetLabel(i);
		pcSubnet = mpcNetlist->GetSubnetAt(pcLabel->GetPosition());
		if ((pcLabel->GetType() != KSLT_Hierarchical) || (pcSubnet == NULL) || mpcNetlist->IsBusLabel(pcLabel) || IsKicadSchemPowerNetName(pcLabel->GetText()))
		{
			continue;
		}
		uiItem = mcModel.FindBoardPin(pcLabel->GetText());
		if (uiItem == ARRAY_ELEMENT_NOT_FOUND)
		{
			pcPinView = NewMalloc<CPinView>();
			pcPinView->Init(0, 0, OppositeRotation(GetKicadSchemRotation(ROT_East, pcLabel->GetAngle())), pcLabel->GetText(), "LVC", false, 1, RADIX_Binary, mpcFonts);
			uiItem = mcModel.AddItem(pcPinView, KSLIK_BoardPin, pcLabel->GetPosition(), NULL, NULL);
			mcModel.AddTerminal(pcSubnet, pcLabel->GetPosition(), pcPinView->GetPortView((size)0), uiItem);
			msCounts.uiBoardPins++;
			continue;
		}
		pcPinView = (CPinView*)mcModel.GetItem(uiItem)->pcView;
		uiTerminal = mcModel.FindPortTerminal(pcPinView->GetPortView((size)0));
		if ((uiTerminal != ARRAY_ELEMENT_NOT_FOUND) && (mcModel.GetTerminal(uiTerminal)->pcSubnet == pcSubnet))
		{
			mcModel.AddTerminal(pcSubnet, pcLabel->GetPosition(), pcPinView->GetPortView((size)0), uiItem);
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Each sheet drawn on the schematic is an instance of its own circuit (see
// AddSheet).  They're left out if there's nothing to make them (see
// DrawsSheets).
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLogicimConverter::AddSheets(void)
{
	size	i;

	for (i = 0; DrawsSheets() && (i < mpcFile->NumSheets()); i++)
	{
		AddSheet(mpcFile->GetSheet(i));
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Tells the board source that the sheet isn't whole in what's made.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLogicimConverter::AddSheetFault(CKicadSchemSheet* pcSheet, EKicadSchemBoardFault eFault, const char* szDetail)
{
	mpcBoardSource->AddFault(eFault, GetSchematicPath(), pcSheet->GetSheetName(), pcSheet->GetSheetFile(), szDetail);
}


//////////////////////////////////////////////////////////////////////////
//
// The circuit's pin with the name, NULL if it has none.
//
//////////////////////////////////////////////////////////////////////////
static CPinView* GetKicadSchemCircuitPin(CArrayTemplatePtr<CPinView>* papcCircuitPins, const char* szName)
{
	size	i;

	for (i = 0; i < papcCircuitPins->NumElements(); i++)
	{
		if (StringCompare(papcCircuitPins->GetPtr(i)->GetName(), szName) == 0)
		{
			return papcCircuitPins->GetPtr(i);
		}
	}
	return NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// Shows the sheet's circuit's pins on its instance where KiCad has them on
// the sheet: on their sides and as far along them.  A pin with no circuit
// pin (a supply's) leaves a gap.  The board source is told of a pin that
// no label in the sheet has the name of, or that's a bus's.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLogicimConverter::LayOutSheetPins(CKicadSchemSheet* pcSheet, CKicadSchemBoard* pcBoard)
{
	CArrayTemplatePtr<CPinView>	apcCircuitPins;
	CArrayKicadSchemPinPlace	asPlaces;
	SKicadSchemPinPlace*		psPlace;
	CArrayInt					aiPositions;
	int32						aiSidePositions[4];
	CPinView*					pcPinView;
	CKicadSchemSheetPin*		pcPin;
	size						i;
	int							iSide;

	asPlaces.Init();
	for (i = 0; i < pcSheet->NumPins(); i++)
	{
		pcPin = pcSheet->GetPin(i);
		psPlace = asPlaces.Add();
		psPlace->sPosition.Init(pcPin->GetPosition()->x, -pcPin->GetPosition()->y);
		psPlace->eAlignment = RotationToPinAlignment(GetKicadSchemRotation(ROT_East, pcPin->GetAngle()));
	}
	aiPositions.Init();
	GetKicadSchemPinPositions(&asPlaces, &aiPositions, aiSidePositions);

	apcCircuitPins.Init();
	GetCircuitPinViews(pcBoard->GetCircuit(), &apcCircuitPins);
	for (i = 0; i < pcSheet->NumPins(); i++)
	{
		pcPin = pcSheet->GetPin(i);
		pcPinView = GetKicadSchemCircuitPin(&apcCircuitPins, pcPin->GetName());
		if (pcPinView != NULL)
		{
			pcPinView->SetSubcircuitAppearance(asPlaces.Get(i)->eAlignment, PAN_Negative, aiPositions.GetValue(i), false, false);
		}
		else if (!IsKicadSchemPowerNetName(pcPin->GetName()))
		{
			AddSheetFault(pcSheet, KSBF_SheetPin, pcPin->GetName());
		}
	}
	apcCircuitPins.Kill();
	aiPositions.Kill();
	asPlaces.Kill();
	for (iSide = 0; iSide < 4; iSide++)
	{
		pcBoard->GetCircuit()->SetPinPositions((EPinAlignment)(PA_Left + iSide), aiSidePositions[iSide]);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// A sheet drawn on the schematic: an instance, named as the sheet, of the
// circuit the board source makes for this use of the sheet's file, its
// pins joined to what KiCad has on the sheet's pins of their names.  The
// instance is put so that they're where the sheet's pins are.  A sheet
// that can't be made is left out, and the board source told.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLogicimConverter::AddSheet(CKicadSchemSheet* pcSheet)
{
	CKicadSchemBoard*			pcBoard;
	CSubcircuitInstanceView*	pcInstance;
	SSubcircuitPinView*			psPin;
	SFloat64Vec2				sPosition;
	SInt32Vec2					sPort;
	size						uiItem;
	size						i;

	pcBoard = mpcBoardSource->GetSheet(pcSheet, mpcBoard);
	if (pcBoard == NULL)
	{
		AddSheetFault(pcSheet, KSBF_NoSheet, NULL);
		gcLogger.Error2(__METHOD__, " Sheet [", pcSheet->GetSheetName(), "]'s schematic [", pcSheet->GetSheetFile(), "] couldn't be made, it's left out.", NULL);
		return;
	}

	LayOutSheetPins(pcSheet, pcBoard);
	pcInstance = NewMalloc<CSubcircuitInstanceView>();
	pcInstance->Init(0, 0, ROT_East, pcSheet->GetSheetName(), pcSheet->GetSheetFile(), pcBoard->GetCircuit(), mpcFonts, KICAD_SCHEM_LOGICIM_PIN_SPACING);

	sPosition = *pcSheet->GetPosition();
	for (i = 0; i < pcSheet->NumPins(); i++)
	{
		psPin = pcInstance->GetPin(pcSheet->GetPin(i)->GetName());
		if (psPin != NULL)
		{
			sPort = psPin->pcPortView->GetGridPosition();
			sPosition = *pcSheet->GetPin(i)->GetPosition() - SFloat64Vec2(sPort.x, sPort.y) * (KICAD_SCHEM_LOGICIM_GRID / KICAD_SCHEM_LOGICIM_SCALE);
			break;
		}
	}
	uiItem = mcModel.AddItem(pcInstance, KSLIK_Subcircuit, &sPosition, NULL, NULL);
	for (i = 0; i < pcSheet->NumPins(); i++)
	{
		psPin = pcInstance->GetPin(pcSheet->GetPin(i)->GetName());
		if (psPin != NULL)
		{
			mcModel.AddTerminal(mpcNetlist->GetSubnetAt(pcSheet->GetPin(i)->GetPosition()), pcSheet->GetPin(i)->GetPosition(), psPin->pcPortView, uiItem);
		}
	}
	msCounts.uiSheets++;
}

