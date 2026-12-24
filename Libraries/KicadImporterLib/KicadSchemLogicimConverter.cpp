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
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLogicimConverter::Init(CKicadSchemFile* pcFile, CKicadSchemNetlist* pcNetlist, CCircuitViews* pcCircuits, CCircuitFonts* pcFonts)
{
	mpcFile = pcFile;
	mpcNetlist = pcNetlist;
	mpcCircuits = pcCircuits;
	mpcFonts = pcFonts;
	mpcProgress = NULL;
	mcModel.Init();
	masRegulated.Init();
	mapcRegulators.Init();
	mapcRailNets.Init();
	mpcFamilies = NULL;
	mbJoinFilters = false;
	masCapacitors.Init();
	masRCFilters.Init();
	mcSymbolItems.Init();
	muiPartRailNets = 0;
	mpcBoard = NULL;
	mpcBoardSource = NULL;
	msCounts.Init();
	mcBuses.Init(pcNetlist, pcFonts, &mcModel, &msCounts);
	mcWiring.Init(pcNetlist, &mcModel, &mcBuses);
	mcPlacer.Init(pcFonts, &mcModel, &mcBuses, &mcWiring, &msCounts);
}


//////////////////////////////////////////////////////////////////////////
//
// The circuits keep what was made.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLogicimConverter::Kill(void)
{
	mcPlacer.Kill();
	mcWiring.Kill();
	mcBuses.Kill();
	mcSymbolItems.Kill();
	masRCFilters.Kill();
	masCapacitors.Kill();
	mapcRailNets.Kill();
	mapcRegulators.Kill();
	masRegulated.Kill();
	mcModel.Kill();
	mpcBoardSource = NULL;
	mpcBoard = NULL;
	mpcFonts = NULL;
	mpcCircuits = NULL;
	mpcNetlist = NULL;
	mpcFile = NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// pcBoard records the pins of the sheet's connectors, so the sheet can be
// drawn as a symbol on another board.  A symbol with a Schematic property
// (another board drawn on this one) is an instance of the board
// pcBoardSource makes from it.  Either may be NULL.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLogicimConverter::SetBoards(CKicadSchemBoard* pcBoard, CKicadSchemBoardSource* pcBoardSource)
{
	mpcBoard = pcBoard;
	mpcBoardSource = pcBoardSource;
}


//////////////////////////////////////////////////////////////////////////
//
// Makes the circuit szTypeName in the circuits from the sheet.  The
// netlist must be built.  Fails if there is already a circuit of the type.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemLogicimConverter::Convert(const char* szTypeName)
{
	if (!Build(szTypeName))
	{
		return false;
	}
	LayOut();
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// The circuit's parts, buses and the wires to make, with the boards the
// sheet draws: all of the circuit that the other circuits, the fonts and
// the boards are asked for, or changed by.  What's left is its own (LayOut).
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemLogicimConverter::Build(const char* szTypeName)
{
	size			i;
	CCircuitView*	pcCircuit;

	pcCircuit = mpcCircuits->Add(szTypeName, ((mpcBoard != NULL) && (mpcBoard->GetFile() != NULL)) ? mpcBoard->GetFile() : mpcCircuits->GetOwnFile());
	if (pcCircuit == NULL)
	{
		return false;
	}
	mcModel.SetCircuit(pcCircuit);

	ReportProgress("Making parts", KICAD_SCHEM_IMPORT_STEP_PARTS);
	FindRegulators();
	for (i = 0; i < mpcFile->NumSymbols(); i++)
	{
		if (!AddSymbol(mpcFile->GetSymbol(i)))
		{
			return false;
		}
	}
	AddSheetLabels();
	AddSheets();
	ReportProgress("Making buses", KICAD_SCHEM_IMPORT_STEP_BUSES);
	FindRailNets();
	JoinSeriesResistors();
	ApplyRegulatedVoltages();
	AddSupplyLabels();
	AddRegulatorSupplies();
	ApplyPowerRails();
	mcBuses.AddTunnels();
	mcBuses.AddBuses();
	RemoveUnconnectedItems();
	ReportProgress("Finding wires", KICAD_SCHEM_IMPORT_STEP_WIRES);
	mcPlacer.AttachItems();
	mcPlacer.MeasureImportBoxes();
	mcPlacer.GroupConnectorPins();
	mcWiring.AddConnections();
	mcPlacer.FindAlignments();
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// The built circuit's components placed and wired, and its knots
// untangled: nearly all of the time a circuit takes to make, and nothing
// but the circuit is read or changed by it.  Stopped (SetStop), the steps
// it hasn't got to are skipped and it isn't told as done.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLogicimConverter::LayOut(void)
{
	PlaceAndRoute();
	if (!IsStopped())
	{
		ReportProgress("Untangling", KICAD_SCHEM_IMPORT_STEP_UNTANGLE);
		mcPlacer.Explode();
	}
	if (!IsStopped())
	{
		ReportProgress("Done", KICAD_SCHEM_IMPORT_STEP_DONE);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Once *piStop isn't zero, which another thread may make it (AtomicStore),
// LayOut stops at its next step (see the class).  NULL, as it is to begin
// with, for a layout that's never stopped.  It isn't held.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLogicimConverter::SetStop(int32* piStop)
{
	mcPlacer.SetStop(piStop);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemLogicimConverter::IsStopped(void)
{
	return mcPlacer.IsStopped();
}


//////////////////////////////////////////////////////////////////////////
//
// pcProgress is told the steps as the circuit is made (see
// CKicadSchemImportProgress), NULL for none.  It isn't held.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLogicimConverter::SetProgress(CKicadSchemImportProgress* pcProgress)
{
	mpcProgress = pcProgress;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLogicimConverter::ReportProgress(const char* szStage, size uiStep)
{
	if ((mpcProgress != NULL) && (mcModel.GetCircuit() != NULL))
	{
		mpcProgress->Progress(mcModel.GetCircuit()->GetTypeName(), szStage, uiStep, KICAD_SCHEM_IMPORT_STEPS);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Placed at fSpread and wired, with room made where connections couldn't
// be (see CKicadSchemLogicimPlacer::MakeRoom; the room stays for the
// spreads after), told as the next placing step (the last placing step
// once there have been as many as there are).  Gives how many connections
// couldn't be wired.  A stopped layout isn't placed again: it has as many
// unwired as it had.
//
//////////////////////////////////////////////////////////////////////////
size CKicadSchemLogicimConverter::PlaceAndRouteAt(float64 fSpread, size* puiPass)
{
	size	uiStep;

	if (IsStopped())
	{
		return msCounts.uiUnconnected;
	}

	uiStep = KICAD_SCHEM_IMPORT_STEP_PLACE + ((*puiPass < KICAD_SCHEM_IMPORT_PLACE_STEPS) ? *puiPass : KICAD_SCHEM_IMPORT_PLACE_STEPS - 1);
	ReportProgress("Placing", uiStep);
	(*puiPass)++;
	mcPlacer.Place(fSpread);
	msCounts.uiUnconnected = mcWiring.Route();
	mcPlacer.MakeRoom();
	return msCounts.uiUnconnected;
}


//////////////////////////////////////////////////////////////////////////
//
// Placed and wired as close as it wires as well as it does spread out.
// The least spread first: if everything is wired there, as it is for
// most circuits, that's all.  Otherwise spread out and, if that wires
// more, halfway between the closest that wires as well and the widest
// that doesn't, a few times.  The circuit is left placed and wired at the
// chosen spread.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLogicimConverter::PlaceAndRoute(void)
{
	size	i;
	size	uiFirstUnconnected;
	size	uiLeastUnconnected;
	float64	fClosest;
	float64	fWorse;
	float64	fSpread;
	bool	bRouted;
	size	uiPass;

	uiPass = 0;
	uiLeastUnconnected = PlaceAndRouteAt(KICAD_SCHEM_LOGICIM_SPREAD_MINIMUM, &uiPass);
	if (uiLeastUnconnected == 0)
	{
		return;
	}
	uiFirstUnconnected = PlaceAndRouteAt(KICAD_SCHEM_LOGICIM_SPREAD_MAXIMUM, &uiPass);
	fClosest = KICAD_SCHEM_LOGICIM_SPREAD_MAXIMUM;
	if (uiLeastUnconnected <= uiFirstUnconnected)
	{
		PlaceAndRouteAt(KICAD_SCHEM_LOGICIM_SPREAD_MINIMUM, &uiPass);
		return;
	}

	fWorse = KICAD_SCHEM_LOGICIM_SPREAD_MINIMUM;
	bRouted = false;
	for (i = 0; i < KICAD_SCHEM_LOGICIM_SPREAD_HALVINGS; i++)
	{
		fSpread = (fClosest + fWorse) / 2;
		msCounts.uiUnconnected = PlaceAndRouteAt(fSpread, &uiPass);
		if (msCounts.uiUnconnected > uiFirstUnconnected)
		{
			fWorse = fSpread;
			bRouted = false;
		}
		else
		{
			fClosest = fSpread;
			bRouted = true;
		}
	}
	if (!bRouted)
	{
		msCounts.uiUnconnected = PlaceAndRouteAt(fClosest, &uiPass);
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemLogicimConverter::AddSymbol(CKicadSchemSymbol* pcSymbol)
{
	CKicadSchemLibSymbol*		pcLibSymbol;
	SKicadSchemLogicPart		sPart;
	bool						bAdded;

	pcLibSymbol = mpcFile->GetLibSymbol(pcSymbol);
	if (pcLibSymbol == NULL)
	{
		return gcLogger.Error2(__METHOD__, " Symbol [", pcSymbol->GetReference(), "] has no library symbol.", NULL);
	}
	if (pcLibSymbol->IsPower())
	{
		return AddPower(pcSymbol, pcLibSymbol);
	}
	if (IsKicadSchemSkippedSymbol(pcSymbol) && !IsKicadSchemConnector(pcSymbol))
	{
		return true;
	}
	if ((mapcRegulators.Find(pcSymbol) != ARRAY_ELEMENT_NOT_FOUND) || AddSupervisor(pcSymbol, pcLibSymbol) || AddOscillator(pcSymbol, pcLibSymbol) || AddAnalogComparator(pcSymbol, pcLibSymbol) ||
		AddSwitch(pcSymbol, pcLibSymbol) || AddSwitchDebouncer(pcSymbol, pcLibSymbol) || AddPowerSwitch(pcSymbol, pcLibSymbol) || AddSegmentDisplay(pcSymbol, pcLibSymbol) ||
		IsKicadSchemHeldOnTransistor(mpcFile, mpcNetlist, pcSymbol) || AddBoardPins(pcSymbol, pcLibSymbol) || AddBoard(pcSymbol, pcLibSymbol))
	{
		return true;
	}

	//A real 74 series part that isn't gates, a memory, a chip with its own view, or gates or flip flops.
	sPart.Init(pcSymbol, pcLibSymbol);
	if (sPart.Parse74Part() && IsPowerUnit(&sPart))
	{
		sPart.Kill();
		return true;
	}
	bAdded = (sPart.Parse74Part() && AddLogic74Block(&sPart)) || ((sPart.ParseMemoryPart() || sPart.ParseChipPart()) && AddChip(&sPart)) || (sPart.ParseFunction() && AddLogicParts(&sPart));
	if (bAdded && sPart.bUnknownFamily)
	{
		AddFamilyFault(&sPart);
	}
	sPart.Kill();
	if (bAdded)
	{
		return true;
	}
	return AddPlaceholder(pcSymbol, pcLibSymbol);
}


//////////////////////////////////////////////////////////////////////////
//
// A tunnel or supply whose subnet has nothing drawn on it but tunnels and
// supplies (a tunnel wired only to parts' power pins, which aren't drawn,
// or a label on a wire to nothing) would be drawn joined to nothing, so
// it's taken out with its terminal, and so isn't wired.  A supply on a
// power rail is kept: the hidden power pins on the rail join it by name.
// Bus tunnels are kept: they're on their bus's splitters.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLogicimConverter::RemoveUnconnectedItems(void)
{
	size							i;
	SKicadSchemLogicimTerminal*		psTerminal;
	SKicadSchemLogicimItem*			psItem;
	CArrayInt						aiRemoved;

	aiRemoved.Init();
	for (i = 0; i < mcModel.NumItems(); i++)
	{
		aiRemoved.Add(0);
	}
	for (i = 0; i < mcModel.NumTerminals(); i++)
	{
		psTerminal = mcModel.GetTerminal(i);
		if (!IsDrawnTerminal(psTerminal) && !IsSubnetDrawn(psTerminal->pcSubnet) && !IsRailSupply(psTerminal))
		{
			aiRemoved.SetValue(psTerminal->uiItem, 1);
		}
	}

	for (i = 0; i < mcModel.NumItems(); i++)
	{
		psItem = mcModel.GetItem(i);
		if (aiRemoved.GetValue(i) != 0)
		{
			if (psItem->eKind == KSLIK_Tunnel)
			{
				msCounts.uiTunnels--;
			}
			else
			{
				msCounts.uiPowers--;
			}
		}
	}
	mcModel.RemoveItems(&aiRemoved);
	aiRemoved.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Whether the terminal is something drawn: a component's pin or a bus's,
// not a tunnel's or a supply's.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemLogicimConverter::IsDrawnTerminal(SKicadSchemLogicimTerminal* psTerminal)
{
	return psTerminal->bBus || (mcModel.GetItem(psTerminal->uiItem)->pcPort == NULL);
}


//////////////////////////////////////////////////////////////////////////
//
// Whether one of the subnet's terminals is drawn (see IsDrawnTerminal).
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemLogicimConverter::IsSubnetDrawn(CKicadSchemSubnet* pcSubnet)
{
	size	i;

	for (i = mcModel.FirstSubnetTerminal(pcSubnet); i != ARRAY_ELEMENT_NOT_FOUND; i = mcModel.NextSubnetTerminal(i))
	{
		if (IsDrawnTerminal(mcModel.GetTerminal(i)))
		{
			return true;
		}
	}
	return false;
}


//////////////////////////////////////////////////////////////////////////
//
// Whether the terminal is a supply's on a power rail (see FindRailNets).
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemLogicimConverter::IsRailSupply(SKicadSchemLogicimTerminal* psTerminal)
{
	return (mcModel.GetItem(psTerminal->uiItem)->eKind == KSLIK_Supply) && IsRailNet(psTerminal->pcSubnet->GetNet());
}


//////////////////////////////////////////////////////////////////////////
//
// The way from the inputs to the output.
//
//////////////////////////////////////////////////////////////////////////
ERotation GetKicadSchemFacing(SFloat64Vec2* psFrom, SFloat64Vec2* psTo)
{
	float64		fDX;
	float64		fDY;

	fDX = psTo->x - psFrom->x;
	fDY = psTo->y - psFrom->y;
	if (fabs(fDX) >= fabs(fDY))
	{
		return (fDX >= 0) ? ROT_East : ROT_West;
	}
	return (fDY > 0) ? ROT_South : ROT_North;
}


//////////////////////////////////////////////////////////////////////////
//
// The pin as a terminal of the view's port.  A chip is told the pin's number.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLogicimConverter::AddPinTerminal(CKicadSchemSymbol* pcSymbol, CKicadSchemLibPin* pcPin, CPortView* pcPortView, size uiItem)
{
	SFloat64Vec2		sPosition;

	mpcFile->GetPinPosition(&sPosition, pcSymbol, pcPin);
	mcModel.AddTerminal(mpcNetlist->GetPinSubnet(pcSymbol, pcPin), &sPosition, pcPortView, uiItem);
	if ((mcModel.GetItem(uiItem)->eKind == KSLIK_Part) && (pcPortView->GetOwner()->GetIntegratedCircuitView() != NULL))
	{
		pcPortView->GetOwner()->AddSchematicPin(pcPortView->GetPortName(0), pcPin->GetNumber());
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
CCircuitView* CKicadSchemLogicimConverter::GetCircuit(void) const { return mcModel.GetCircuit(); }
SKicadSchemLogicimCounts* CKicadSchemLogicimConverter::GetCounts(void) { return &msCounts; }
void CKicadSchemLogicimConverter::SetFamilies(CFamilyVoltageConfigurationStore* pcFamilies) { mpcFamilies = pcFamilies; }
void CKicadSchemLogicimConverter::SetJoinFilters(bool bJoinFilters) { mbJoinFilters = bJoinFilters; }
size CKicadSchemLogicimConverter::NumRCFilters(void) const { return masRCFilters.NumElements(); }
SKicadSchemLogicimRC* CKicadSchemLogicimConverter::GetRCFilter(size uiIndex) { return masRCFilters.Get(uiIndex); }
CKicadSchemLogicimModel* CKicadSchemLogicimConverter::GetModel(void) { return &mcModel; }
CKicadSchemLogicimBuses* CKicadSchemLogicimConverter::GetBuses(void) { return &mcBuses; }
