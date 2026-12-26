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
#ifndef __KICAD_SCHEM_LOGICIM_CONVERTER_H__
#define __KICAD_SCHEM_LOGICIM_CONVERTER_H__
#include "BaseLib/ArrayTemplate.h"
#include "BaseLib/ArrayChars.h"
#include "LogicimLib/CircuitViews.h"
#include "LogicimLib/RCFilterView.h"
#include "LogicimLib/MemoryParts.h"
#include "KicadLib/KicadSchemNetlist.h"
#include "KicadSchemImportProgress.h"
#include "KicadSchemLogicFunction.h"
#include "KicadSchemLogicimModel.h"
#include "KicadSchemLogicimCounts.h"
#include "KicadSchemPassives.h"
#include "KicadSchemLogicimBuses.h"
#include "KicadSchemLogicimWiring.h"
#include "KicadSchemLogicimPlacer.h"
#include "KicadSchemBoards.h"


class CCircuitFonts;
struct SKicadSchemLogicPins;
class CFamilyVoltageConfigurationStore;
class CPinView;
class CSubcircuitInstanceView;


//The grid units between the pins of the parts made for KiCad's symbols (subcircuit instances, 74 series parts and
//gates): a KiCad grid unit, so a tunnel fits on each pin and a splitter's ends line up with them.
#define KICAD_SCHEM_LOGICIM_PIN_SPACING		2

//How far the components are spread out from where KiCad has them (scaled), at most and at least, and how many times the
//spread between is halved looking for the least that wires as well as the most.
#define KICAD_SCHEM_LOGICIM_SPREAD_MAXIMUM	1.5
#define KICAD_SCHEM_LOGICIM_SPREAD_MINIMUM	1.0
#define KICAD_SCHEM_LOGICIM_SPREAD_HALVINGS	3


//How a gate's pins lie: its inputs (indices into the pins) in letter order, its output, and the centres of all its
//pins, of its inputs and of its outputs.
struct SKicadSchemLogicLayout
{
	CArraySize		auiInputs;
	size			uiOutput;
	SFloat64Vec2	sCentre;
	SFloat64Vec2	sInputs;
	SFloat64Vec2	sOutputs;
};


//The ports of a part drawn with its buses, in its view's order: where each one's pin is on the sheet, its name in a pin
//layout, its first bit's pin (an index into the part's), its bus (uiNumBits 0 for a port that isn't one), and the lines
//of the buses, one bus's after another's.
struct SKicadSchemLogicBusPorts
{
	CArrayFloat64Vec2						asPositions;
	CArrayChars								aszNames;
	CArraySize								auiFirstPins;
	CArrayKicadSchemLogicimBusPort			asBuses;
	CArrayTemplatePtr<CKicadSchemSubnet>	apcLines;

	void	Init(void);
	void	Kill(void);
};


//Which of a part's supplies a power pin is: its VCC, or for a part with two its VCC(A), its VCC(B) (see SLogic74Part's
//szSecondVccPins) or its ground.
enum EKicadSchemPowerPin
{
	KSPP_Vcc,
	KSPP_SecondVcc,
	KSPP_Ground,
};


//A symbol's logic part as its name says: a real 74 series part (see Parse74Part), the function of its gates or flip
//flops (KSLF_None if it isn't parsed as one), a memory (see ParseMemoryPart), or a chip with its own view (see
//ParseChipPart), with its family ("LVC") and part type
//("74LVC00").
struct SKicadSchemLogicPart
{
	CKicadSchemSymbol*			pcSymbol;
	CKicadSchemLibSymbol*		pcLibSymbol;
	EKicadSchemLogicFunction	eFunction;
	CChars						szFamily;
	bool						bUnknownFamily;  //There are no timings for the family its name says, which is
	CChars						szUnknownFamily;  //szUnknownFamily: szFamily is LVC.
	CChars						szPartType;
	SMemoryPart*				psMemory;  //NULL if it isn't a memory.
	ELogicBlockKind				eChip;  //LBK_NumKinds if it isn't a chip with its own view.
	CChars						szContents;  //A memory's contents' file, its full path, or empty.

	void	Init(CKicadSchemSymbol* pcSymbol, CKicadSchemLibSymbol* pcLibSymbol);
	void	Kill(void);
	bool	Parse74Part(void);
	bool	ParseFunction(void);
	bool	ParseMemoryPart(void);
	bool	ParseChipPart(void);
	void	UseKnownFamily(void);
};


//A voltage regulator's output: the net it drives and its voltage, the regulator and the net of its input, its feed.
struct SKicadSchemLogicimRegulated
{
	CKicadSchemNet*		pcNet;
	float32				fVoltage;
	CKicadSchemSymbol*	pcSymbol;
	CKicadSchemSymbol*	pcOutputSymbol;  //The regulator, or the inductor on a switching one's output.
	CKicadSchemLibPin*	pcOutput;
	CKicadSchemLibPin*	pcInput;
	CKicadSchemNet*		pcFeed;  //The input's net.
	CKicadSchemLibPin*	pcGroundPin;
	CKicadSchemNet*		pcGround;  //The ground pin's net.
};


//A series resistor that's an RC filter, not a wire (see JoinSeriesResistors): R x C of KICAD_SCHEM_LOGICIM_SLOW_RC or
//more, C the capacitance on its load's side (apcNets[iLoad]), the side it charges.  Resistors in parallel, between
//the same two nets, are one filter: sResistor is the first, its fValue their parallel resistance.  A diode across it
//charges the capacitor quickly one way.
struct SKicadSchemLogicimRC
{
	SKicadSchemPassiveElement	sResistor;
	int							iLoad;
	float64						fCapacitance;  //Farads.
	ERCFilterDiode				eDiode;
};


typedef CArrayTemplate<SKicadSchemLogicimRC>	CArrayKicadSchemLogicimRC;


//Where a series resistor stops being a wire: R x C of 1ns.  Where no capacitor is drawn its load is estimated: each input
//at its family's capacitance (KICAD_SCHEM_LOGICIM_INPUT_CAPACITANCE when not known), the net's wiring and each connector
//pin on it, standing for the backplane and the boards beyond.
#define KICAD_SCHEM_LOGICIM_SLOW_RC						1e-9
#define KICAD_SCHEM_LOGICIM_NO_LOAD_SIDE				-1  //See GetLoadSide.

//The least resistance that has an output behind it lose to another, in ohms (see AddOutputResistor): an output has some
//tens of its own.
#define KICAD_SCHEM_LOGICIM_WEAK_OUTPUT					100

#define KICAD_SCHEM_LOGICIM_INPUT_CAPACITANCE			5e-12
#define KICAD_SCHEM_LOGICIM_WIRING_CAPACITANCE			3e-12
#define KICAD_SCHEM_LOGICIM_CONNECTOR_CAPACITANCE		10e-12


//How long an imported supply takes to rise as the simulation starts: a regulator charging the 100uF on its output.
#define KICAD_SCHEM_LOGICIM_RISE_TIME		1000000  //Nanoseconds.


typedef CArrayTemplate<SKicadSchemLogicimRegulated>		CArrayKicadSchemLogicimRegulated;


//Makes a Logicim circuit from one KiCad sheet.
//
//Each symbol becomes the components Logicim has for it.  A real 74 series part (see SLogic74Part) is placed as KiCad
//has it: each unit of a part drawn as units (a 74LVC00's "_Multi" symbol) is a 74 series unit, and a part drawn whole is
//a 74 series package, both named as the part.  A gate part's pins are found by their names ("1A", "1B" and "1Y"; "A"
//and "Y" on a single gate part, which is a unit) or, if they have no names, by their types; any other part's pins by
//the labels of its package's pins, which are drawn where the symbol has them (see AddLogic74Block).  A 74 series gate or flip flop that isn't a part there's a row
//for becomes a generic gate (or D flip flop) for each of its gates.  A power symbol becomes a ground or a positive
//supply of its voltage ("+3V3" is 3.3V), and a net a label names as a supply ("GND", "3.3V", "VCC"; see
//IsKicadSchemSupplyLabel) gets one beside the label (see AddSupplyLabels), but not a negative one ("-5V").  Power pins aren't drawn: a part whose VCC
//and GND nets have supplies is on those nets as power rails, its power pins hidden and joined to the rails by name,
//and the supplies on them are on the rails too; a part whose nets don't has implied power (see ApplyPowerRails).  A
//voltage regulator becomes a Regulator on its output's rail, its input, output and ground pins wired (see
//AddRegulatorSupplies; its output's voltage is still each IC's implied Vcc, see ApplyRegulatedVoltages).  Regulators
//are found before anything else (FindRegulators), so a power symbol on a regulator's output becomes a tunnel of its
//net's name, not a supply: the regulator is the net's only supply.  A series resistor (neither end on a supply)
//joins its two nets into one, its output told of it if it's large (see AddOutputResistor), unless it's an RC filter, which becomes an RC element from its driven net to the other
//(see JoinSeriesResistors, AddRCFilters); one from a supply to a net something reads is a pull (see AddPulls).  A
//DS1813 becomes a reset supervisor (see AddSupervisor), an oscillator a clock (see AddOscillator), a comparator on IsKicadSchemComparatorPart's list an analog
//comparator (see AddAnalogComparator).  The HCP65's switches, switch debouncer, low side switch and segment displays become
//those (see KicadSchemLogicimConverterSwitches.cpp).  Every supply made rises over KICAD_SCHEM_LOGICIM_RISE_TIME as the simulation
//starts.  A connector (a board's edge connector) becomes the circuit's pins, one for each net on it that isn't a
//supply's (see AddBoardPins).  Resistors and resistor networks, capacitors and capacitor networks, inductors, diodes,
//LEDs, mounting holes, net ties, test points and power flags aren't drawn themselves.  Any other symbol becomes an
//instance of a placeholder subcircuit made for its library symbol and unit: an empty circuit with a pin for each of its
//shown pins, on the side KiCad draws it, so it can be wired and its logic filled in later.  A hierarchical sheet becomes
//an instance of a circuit made from its file for that sheet alone, joined by the names of its pins (see AddSheets); it's
//left out if there's no board source to make it.
//
//A subnet that is part of a bigger net (it's joined to the rest by labels) gets a tunnel named as the net at each of
//its labels, so each subnet is wired on its own, as KiCad drew it.  A tunnel or supply on a subnet with nothing else drawn on it (wired only to
//parts' left out power pins, or to nothing) isn't made.  A tunnel or supply KiCad has right on a pin is
//attached to the pin's port: port to port, pointing away from it, and moving with it.  The terminals of each subnet are
//wired as a tree in the order KiCad's wires join them, each connection hinted to bend as KiCad's wire first
//bends.  Connections between the same two components are routed as a run (see CTraceAutoConnector).
//
//A bus becomes a bus of its members in Logicim.  Each run of its entries on one side of it (a column of entries
//tapping a bus going up and down) becomes a splitter, its ends in the order KiCad's entries are, joined to the
//members' wires.  A splitter has an end for each member it taps and, if the bus has others, an end for the rest.  The
//splitters of a bus are wired to each other along it, and a bus whose name is on other buses gets a tunnel at each of
//its labels.
//
//Two components that are all of a subnet, joined by one straight wire in KiCad, are lined up wherever they're placed
//(the one with fewer connections is moved), and moving them clear of the others would rather move them along their
//line than off it (see KICAD_SCHEM_LOGICIM_ALIGN_WEIGHT).
//
//The components are first placed as close as KiCad has them (KICAD_SCHEM_LOGICIM_SPREAD_MINIMUM) and wired, with room
//made where connections couldn't be (CKicadSchemLogicimPlacer::MakeRoom).  If that wires them all it's kept, as it is
//for nearly every circuit.  Otherwise they're spread out (like raisins in rising dough,
//KICAD_SCHEM_LOGICIM_SPREAD_MAXIMUM) and, if that wires more, the spread halfway between the closest that wired as many
//and the widest that didn't is tried, KICAD_SCHEM_LOGICIM_SPREAD_HALVINGS times, and the closest that wired as many is
//kept.
//
//Then dense areas, where the wires knot (turn and cross a lot), are exploded a few times: space is put in across
//each one, up and down and left and right (so what's lined up stays lined up), and it's rewired.  An explosion is
//kept if it wires as well and leaves fewer knots over the limit in the dense areas.
//
//All that placing and exploding (LayOut) is nearly all of the time a circuit takes, so it can be stopped (SetStop): a
//stopped layout finishes the placing or the explosion it is in the middle of (up to a second, for the biggest of the
//Audio Board's boards), skips the rest and leaves the circuit as far as it got, to be thrown away.
//Design page: Libraries/LogicimLib/Docs/logicim/design.md
class CKicadSchemLogicimConverter
{
protected:
	CKicadSchemFile*					mpcFile;
	CKicadSchemNetlist*					mpcNetlist;
	CCircuitViews*						mpcCircuits;
	CCircuitFonts*						mpcFonts;
	CKicadSchemLogicimModel				mcModel;
	CFamilyVoltageConfigurationStore*	mpcFamilies;  //For inputs' capacitance; NULL for the default's.
	bool								mbJoinFilters;  //Join RC filters too, for logic without timing (the decode).
	CArrayKicadSchemPassiveElement		masCapacitors;
	CArrayKicadSchemLogicimRC			masRCFilters;
	CHashMapTemplate<CKicadSchemSymbol*, size>	mcSymbolItems;  //A symbol to its first item, while resistors are joined.
	CArrayKicadSchemLogicimRegulated	masRegulated;
	CArrayTemplatePtr<CKicadSchemSymbol>	mapcRegulators;  //The symbols FindRegulators made regulators.
	CArrayTemplatePtr<CKicadSchemNet>	mapcRailNets;  //The nets of ICs' power pins, then of regulators.
	size								muiPartRailNets;  //How many of mapcRailNets are ICs'.
	CKicadSchemLogicimBuses				mcBuses;
	CKicadSchemLogicimWiring			mcWiring;
	CKicadSchemLogicimPlacer			mcPlacer;
	CKicadSchemBoard*					mpcBoard;  //The board the sheet is, its connectors' pins recorded.  NULL for none.
	CKicadSchemBoardSource*				mpcBoardSource;  //Where boards drawn as symbols come from.  NULL to make them placeholders.
	SKicadSchemLogicimCounts			msCounts;
	CKicadSchemImportProgress*			mpcProgress;  //Told the steps, NULL for none.

public:
	void							Init(CKicadSchemFile* pcFile, CKicadSchemNetlist* pcNetlist, CCircuitViews* pcCircuits, CCircuitFonts* pcFonts);
	void							Kill(void);

	void							SetBoards(CKicadSchemBoard* pcBoard, CKicadSchemBoardSource* pcBoardSource);
	void							SetProgress(CKicadSchemImportProgress* pcProgress);
	void							SetStop(int32* piStop);
	bool							IsStopped(void);
	bool							Convert(const char* szTypeName);
	bool							Build(const char* szTypeName);
	void							LayOut(void);

	CCircuitView*					GetCircuit(void) const;
	SKicadSchemLogicimCounts*		GetCounts(void);
	void							SetFamilies(CFamilyVoltageConfigurationStore* pcFamilies);
	void							SetJoinFilters(bool bJoinFilters);
	size							NumRCFilters(void) const;
	SKicadSchemLogicimRC*			GetRCFilter(size uiIndex);
	CKicadSchemLogicimModel*		GetModel(void);
	CKicadSchemLogicimBuses*		GetBuses(void);

protected:
	bool							AddSymbol(CKicadSchemSymbol* pcSymbol);
	bool							AddPower(CKicadSchemSymbol* pcSymbol, CKicadSchemLibSymbol* pcLibSymbol);
	void							AddSupplyLabels(void);
	bool							HasSupply(CKicadSchemNet* pcNet);
	CKicadSchemLabel*				FindSupplyLabel(CKicadSchemNet* pcNet, CKicadSchemSubnet** ppcSubnet);
	CComponentView*					NewSupply(const char* szName, float32 fVoltage, float64 fAngle, ERotation eGroundUpright, ERotation ePositiveUpright);
	bool							AddBoardPins(CKicadSchemSymbol* pcSymbol, CKicadSchemLibSymbol* pcLibSymbol);
	CKicadSchemBoardConnector*		AddBoardConnector(CKicadSchemSymbol* pcSymbol, CKicadSchemLibSymbol* pcLibSymbol);
	void							AddBoardPin(CKicadSchemSymbol* pcSymbol, CKicadSchemLibPin* pcPin, CKicadSchemBoardConnector* pcConnector);
	void							JoinBoardPin(CKicadSchemSymbol* pcSymbol, CKicadSchemLibPin* pcPin, CKicadSchemBoardConnector* pcConnector, size uiItem);
	void							AddBoardPinView(CKicadSchemSymbol* pcSymbol, CKicadSchemLibPin* pcPin, CKicadSchemBoardConnector* pcConnector, const char* szName);
	ERotation						GetBoardPinFacing(CKicadSchemSymbol* pcSymbol, CKicadSchemLibPin* pcPin, SFloat64Vec2* psOuter);
	void							FindRegulators(void);
	bool							AddRegulator(CKicadSchemSymbol* pcSymbol, CKicadSchemLibSymbol* pcLibSymbol);
	void							AddRegulatedNets(CKicadSchemSymbol* pcSymbol, CKicadSchemLibSymbol* pcLibSymbol, float32 fVoltage, CKicadSchemLibPin* pcInput, CKicadSchemLibPin* pcGroundPin);
	void							AddRegulatedNet(CKicadSchemSymbol* pcSymbol, CKicadSchemSymbol* pcOutputSymbol, CKicadSchemLibPin* pcOutput, float32 fVoltage, CKicadSchemLibPin* pcInput, CKicadSchemLibPin* pcGroundPin);
	bool							AddSwitchingRegulator(CKicadSchemSymbol* pcSymbol, CKicadSchemLibSymbol* pcLibSymbol);
	float32							GetFeedbackVoltage(CKicadSchemSymbol* pcSymbol, CKicadSchemLibSymbol* pcLibSymbol, CKicadSchemNet* pcOutput, CKicadSchemNet* pcGround);
	CKicadSchemLibPin*				GetInductorOutput(CKicadSchemNet* pcNet, CKicadSchemSymbol** ppcInductor);
	bool							AddLogicParts(SKicadSchemLogicPart* psPart);
	bool							AddLogic74Block(SKicadSchemLogicPart* psPart);
	bool							AddChip(SKicadSchemLogicPart* psPart);
	void							FindContents(SKicadSchemLogicPart* psPart);
	bool							AddLogicBlock(SKicadSchemLogicPart* psPart, bool bUnit, int iUnit, bool bBuses);
	void							AddLogic74BlockView(SKicadSchemLogicPart* psPart, CArrayTemplatePtr<CKicadSchemLibPin>* papcPins, CArrayFloat64Vec2* pasPositions, CComponentView* pcView, bool bUnit);
	bool							IsPowerUnit(SKicadSchemLogicPart* psPart);
	bool							AddLogic74BusPort(SKicadSchemLogicPart* psPart, CPortView* pcPortView, CArrayTemplatePtr<CKicadSchemLibPin>* papcPins, CArrayFloat64Vec2* pasPositions, CArrayPortViewPtr* papcPorts, SKicadSchemLogicBusPorts* psPorts);
	CComponentView*				AddLogic74BusView(SKicadSchemLogicPart* psPart, CArrayTemplatePtr<CKicadSchemLibPin>* papcPins, CArrayFloat64Vec2* pasPositions, CComponentView* pcUnplaced, SKicadSchemLogicBusPorts* psPorts);
	bool							AddLogic74Buses(SKicadSchemLogicPart* psPart, CArrayTemplatePtr<CKicadSchemLibPin>* papcPins, CArrayFloat64Vec2* pasPositions);
	void							CollectLogic74Pins(SKicadSchemLogicPart* psPart, CArrayTemplatePtr<CKicadSchemLibPin>* papcPins, CArrayFloat64Vec2* pasPositions);
	void							CollectLogicPins(SKicadSchemLogicPart* psPart, SKicadSchemLogicPins* psPins);
	void							AddLogicPart(SKicadSchemLogicPart* psPart, SKicadSchemLogicPins* psPins, size uiGroup);
	bool							AddLogic74Part(SKicadSchemLogicPart* psPart, SKicadSchemLogicPins* psPins);
	void							AddLogic74Unit(SKicadSchemLogicPart* psPart, int iUnit, SKicadSchemLogicPins* psPins, SKicadSchemLogicLayout* psLayout, ERotation eRotation);
	void							AddLogic74Package(SKicadSchemLogicPart* psPart, SKicadSchemLogicPins* psPins, SKicadSchemLogicLayout* psLayout, ERotation eRotation);
	bool							AddBoard(CKicadSchemSymbol* pcSymbol, CKicadSchemLibSymbol* pcLibSymbol);
	const char*						GetBoardField(CKicadSchemSymbol* pcSymbol, CKicadSchemLibSymbol* pcLibSymbol, const char* szName);
	const char*						GetSchematicPath(void);
	void							AddBoardFault(CKicadSchemSymbol* pcSymbol, EKicadSchemBoardFault eFault, const char* szDetail);
	void							AddFamilyFault(SKicadSchemLogicPart* psPart);
	void							AddBoardSupply(CKicadSchemSymbol* pcSymbol, CKicadSchemLibPin* pcPin, CKicadSchemBoard* pcBoard);
	void							AddHiddenJoinedPins(CKicadSchemSymbol* pcSymbol, CKicadSchemLibSymbol* pcLibSymbol, CArrayTemplatePtr<CKicadSchemLibPin>* papcPins);
	void							JoinBoardPins(CKicadSchemSymbol* pcSymbol, CArrayTemplatePtr<CKicadSchemLibPin>* papcPins, CKicadSchemBoard* pcBoard, CSubcircuitInstanceView* pcInstance, size uiItem);
	CSubcircuitInstanceView*		AddSubcircuitInstance(CKicadSchemSymbol* pcSymbol, CCircuitView* pcSubcircuit, size* puiItem);
	void							LayOutBoardPins(CArrayTemplatePtr<CKicadSchemLibPin>* papcPins, CKicadSchemBoard* pcBoard);
	size							NumSheetJoins(CKicadSchemSubnet* pcSubnet);
	bool							IsSheetDriven(CKicadSchemSubnet* pcSubnet);
	bool							DrawsSheets(void);
	bool							IsSheet(void);
	void							AddSheetLabels(void);
	void							AddSheets(void);
	void							AddSheet(CKicadSchemSheet* pcSheet);
	void							AddSheetFault(CKicadSchemSheet* pcSheet, EKicadSchemBoardFault eFault, const char* szDetail);
	void							LayOutSheetPins(CKicadSchemSheet* pcSheet, CKicadSchemBoard* pcBoard);
	bool							AddPlaceholder(CKicadSchemSymbol* pcSymbol, CKicadSchemLibSymbol* pcLibSymbol);
	CCircuitView*					GetPlaceholderCircuit(CKicadSchemSymbol* pcSymbol, CKicadSchemLibSymbol* pcLibSymbol);
	void							GetPlaceholderPins(CKicadSchemSymbol* pcSymbol, CKicadSchemLibSymbol* pcLibSymbol, CArrayTemplatePtr<CKicadSchemLibPin>* papcPins, CArrayChars* paszNames);
	void							ApplyRegulatedVoltages(void);
	void							FindRailNets(void);
	bool							IsRailNet(CKicadSchemNet* pcNet);
	bool							IsPartRailNet(CKicadSchemNet* pcNet);
	CKicadSchemNet*					GetPowerPinNet(CKicadSchemSymbol* pcSymbol, EKicadSchemPowerPin ePower);
	void							GetPowerPinNets(CKicadSchemSymbol* pcSymbol, EKicadSchemPowerPin ePower, CArrayTemplatePtr<CKicadSchemNet>* papcNets);
	float32							GetPartRegulatedVoltage(CKicadSchemSymbol* pcSymbol, EKicadSchemPowerPin ePower);
	bool							HasNetSupply(CKicadSchemNet* pcNet);
	void							AddRegulatorSupplies(void);
	void							ApplyPowerRails(void);
	bool							AddOscillator(CKicadSchemSymbol* pcSymbol, CKicadSchemLibSymbol* pcLibSymbol);
	bool							AddSupervisor(CKicadSchemSymbol* pcSymbol, CKicadSchemLibSymbol* pcLibSymbol);
	bool							AddAnalogComparator(CKicadSchemSymbol* pcSymbol, CKicadSchemLibSymbol* pcLibSymbol);
	bool							AddSwitch(CKicadSchemSymbol* pcSymbol, CKicadSchemLibSymbol* pcLibSymbol);
	bool							AddSwitchDebouncer(CKicadSchemSymbol* pcSymbol, CKicadSchemLibSymbol* pcLibSymbol);
	bool							AddPowerSwitch(CKicadSchemSymbol* pcSymbol, CKicadSchemLibSymbol* pcLibSymbol);
	bool							AddSegmentDisplay(CKicadSchemSymbol* pcSymbol, CKicadSchemLibSymbol* pcLibSymbol);
	size							AddPartView(CComponentView* pcView, CKicadSchemSymbol* pcSymbol);
	void							AddNamedPinTerminals(CKicadSchemSymbol* pcSymbol, CKicadSchemLibSymbol* pcLibSymbol, CComponentView* pcView, size uiItem);
	bool							IsPinJoined(CKicadSchemSymbol* pcSymbol, CKicadSchemLibPin* pcPin);
	void							AddLinkedPinTerminal(CKicadSchemSymbol* pcSymbol, CKicadSchemLibPin* pcPin, CPortView* pcPortView, size uiItem);
	void							JoinSeriesResistors(void);
	bool							IsSupplyNet(CKicadSchemNet* pcNet);
	bool							IsNetDriven(CKicadSchemNet* pcNet);
	bool							CanNetBeLetGo(CKicadSchemNet* pcNet);
	bool							HasNetConnector(CKicadSchemNet* pcNet);
	float64							GetDrawnCapacitance(CKicadSchemNet* pcNet);
	float64							GetNetCapacitance(CKicadSchemNet* pcNet);
	float64							GetPinCapacitance(SKicadSchemNetPin* psPin);
	int								GetLoadSide(SKicadSchemPassiveElement* psResistor);
	void							NameNetGroups(CArrayKicadSchemPassiveElement* pasJoined);
	void							AddResistorTunnels(SKicadSchemPassiveElement* psResistor);
	void							AddOutputResistor(SKicadSchemPassiveElement* psResistor);
	SKicadSchemNetPin*				GetOnlyOutput(CKicadSchemNet* pcNet, CKicadSchemSymbol* pcResistor);
	void							AddSlowRC(SKicadSchemPassiveElement* psResistor, int iLoad, float64 fCapacitance);
	void							KeepPull(CArrayKicadSchemPassiveElement* pasPulls, SKicadSchemPassiveElement* psResistor, int iSupply);
	void							AddPulls(CArrayKicadSchemPassiveElement* pasPulls);
	void							AddPull(SKicadSchemPassiveElement* psResistor);
	float64							GetGroupCapacitance(CKicadSchemNet* pcNet);
	bool							IsNetRead(CKicadSchemNet* pcNet);
	float32							GetSupplyNetVoltage(CKicadSchemNet* pcNet);
	void							AddRCFilters(void);
	ERCFilterDiode					GetRCFilterDiode(SKicadSchemLogicimRC* psRC, CArrayKicadSchemPassiveElement* pasDiodes);
	float32							GetRegulatedVoltage(CKicadSchemSymbol* pcSymbol, EKicadSchemPowerPin ePower);
	float32							GetNetRegulatedVoltage(CKicadSchemNet* pcNet);
	void							RemoveUnconnectedItems(void);
	bool							IsDrawnTerminal(SKicadSchemLogicimTerminal* psTerminal);
	bool							IsSubnetDrawn(CKicadSchemSubnet* pcSubnet);
	bool							IsRailSupply(SKicadSchemLogicimTerminal* psTerminal);
	void							PlaceAndRoute(void);
	size							PlaceAndRouteAt(float64 fSpread, size* puiPass);
	void							ReportProgress(const char* szStage, size uiStep);

	void							AddPinTerminal(CKicadSchemSymbol* pcSymbol, CKicadSchemLibPin* pcPin, CPortView* pcPortView, size uiItem);
};


#endif // __KICAD_SCHEM_LOGICIM_CONVERTER_H__

