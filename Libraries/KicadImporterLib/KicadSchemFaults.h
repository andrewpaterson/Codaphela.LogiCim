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
#ifndef __KICAD_SCHEM_FAULTS_H__
#define __KICAD_SCHEM_FAULTS_H__
#include "BaseLib/Chars.h"
#include "BaseLib/ArrayChars.h"
#include "BaseLib/ArrayTemplate.h"
#include "BaseLib/ArrayTemplatePtr.h"
#include "LogicimLib/FaultMarks.h"


//The most places of a fault that a list names; the rest are counted.
#define KICAD_SCHEM_FAULT_PLACES_SHOWN	4

//The list of the parts that have no pinout.
#define KICAD_SCHEM_NO_PINOUTS	"Parts whose pins weren't checked, as they have no datasheet"

//The list of the marks that are on no fault.
#define KICAD_SCHEM_UNFOUND_MARKS	"Marks whose fault wasn't found"


class CKicadSchemDesign;
class CKicadSchemSymbol;
struct SKicadSchemDesignPin;


//A fault in the wiring of a schematic, by the check that finds it.
enum EKicadSchemFault
{
	KSF_NoSupply,  //A chip's supply or ground pin that nothing supplies.
	KSF_WrongSupply,  //A chip's supply pin on a ground, or its ground pin on a supply.
	KSF_SuppliesJoined,  //Supplies of two voltages, or a supply and a ground, are one net.
	KSF_TwoSources,  //Two regulators' outputs are one net.
	KSF_NotDriven,  //A chip's input that nothing can drive or pull.
	KSF_OutputsJoined,  //Two outputs that are always on are one net.
	KSF_OutputOnSupply,  //An output that's always on is on a supply or a ground.
	KSF_SignalMoved,  //A signal that crosses to another board on a pin the other side has something else on.
	KSF_SignalOpen,  //A signal a board needs, on a pin the other side leaves open.
	KSF_GroundOpen,  //One of the ground pins that join two boards, left open while others are joined.
	KSF_BitsOutOfOrder,  //A bus whose bits come back in another order than they left.
	KSF_SupplyOutOfRange,  //A chip's supply that is less or more than its datasheet says it works at.
	KSF_HighTooLow,  //A high that is less than an input is sure to take as one.
	KSF_HighTooHigh,  //A high that is more than an input may be given.
	KSF_PullUpTooLow,  //A pull-up to a supply that is less than the high its net is driven to.
	KSF_WrongPinout,  //A symbol whose pins aren't where its part's datasheet has them.
	KSF_OutputsFight,  //Two outputs drive a net to different levels at once, as a test runs.
	KSF_ControlFloats,  //A chip's clock, enable or reset that nothing drives for a time, as a test runs.
	KSF_InputFloats,  //An input that nothing drives as its chip takes it in, as a test runs.
	KSF_SetupShort,  //An input that changes too soon before its chip takes it in, or as it's writing, as a test runs.
	KSF_HoldShort,  //An input that changes too soon after its chip takes it in, as a test runs.
	KSF_PulseShort,  //A clock, enable or reset that lasts for less than its chip needs, as a test runs.
	KSF_NotReset,  //A flip-flop, or what reaches a clock, enable or reset, that a reset leaves as it powered up, as a test runs.
	KSF_Count
};


//Where a schematic's fault is: the design it was found in and the place of the schematic there, "B3/B2" (see
//SKicadSchemPlace).
struct SKicadSchemFaultPlace
{
	CChars	szDesign;  //The design's schematic.
	CChars	szPath;

	void	AppendText(CChars* pszText);
};


//A fault of a schematic, at the pin of the part it's told of.  One found at several of the places its schematic is in is
//one fault.
struct SKicadSchemFault
{
	EKicadSchemFault						eFault;
	CChars									szSchematic;  //The board's, or the sheet's.
	CChars									szBoard;  //The schematic of the board it's in, whose file keeps the marks on it.
	CChars									szReference;
	CChars									szSymbol;  //The part's symbol's id in the schematic.
	CChars									szPin;  //The pin's number.
	CChars									szText;  //What's wrong.
	EFaultMark								eMark;
	CChars									szMark;  //The mark's text.
	CArrayTemplate<SKicadSchemFaultPlace>	asPlaces;

	void	Init(EKicadSchemFault eFault, const char* szSchematic, const char* szBoard, CKicadSchemSymbol* pcSymbol, const char* szPin, const char* szText);
	void	Kill(void);

	void	GetMark(SFaultMark* psMark);
	bool	IsAt(const char* szDesign, const char* szPath);
};


//A mark of a board's (see CFaultMarks) that is on none of its faults: it was put right, or is only at a place that
//wasn't checked.
struct SKicadSchemUnfoundMark
{
	CChars		szBoard;  //Its schematic.
	SFaultMark	sMark;

	void	Init(const char* szSchematic, SFaultMark* psMark);
	void	Kill(void);
	void	GetText(CChars* pszText);
};


//The faults found in one design or many (see CheckKicadSchemDesign).  A board that several designs have, or one has
//several times, is checked at each place, as what's joined to it differs, and a fault is told with the places it's
//found at, unless that's every one: then it's the schematic's own.  Those that are marked (SetMarks) are listed after the
//new ones, by their mark.
class CKicadSchemFaults
{
protected:
	CArrayTemplatePtr<SKicadSchemFault>	mapsFaults;
	CArrayChars							maszSchematics;  //Each place checked, by its schematic.
	CArrayChars							maszNoPinouts;  //Each part number once.
	size								muiDesigns;
	CArrayTemplate<SKicadSchemUnfoundMark>	masUnfound;

public:
	void				Init(void);
	void				Kill(void);

	void				StartDesign(CKicadSchemDesign* pcDesign);
	void				Add(EKicadSchemFault eFault, CKicadSchemDesign* pcDesign, SKicadSchemDesignPin* psPin, const char* szText);
	void				AddFirsts(EKicadSchemFault eFault, CKicadSchemDesign* pcDesign, CArrayTemplate<SKicadSchemDesignPin>* pasPins, const char* szBefore, const char* szOn);
	void				AddNoPinout(const char* szPartNumber);
	void				ClearMarks(void);
	void				SetMarks(const char* szBoard, CFaultMarks* pcMarks);
	void				Sort(void);

	size				NumDesigns(void) const;
	size				NumFaults(void) const;
	size				NumFaults(EFaultMark eMark);
	SKicadSchemFault*	GetFault(size uiIndex);
	CArrayChars*		GetNoPinouts(void);
	size				NumUnfoundMarks(void) const;
	SKicadSchemUnfoundMark*	GetUnfoundMark(size uiIndex);
	bool				IsEverywhere(SKicadSchemFault* psFault);
	void				GetText(SKicadSchemFault* psFault, CChars* pszText);
	void				GetPlacesText(SKicadSchemFault* psFault, CChars* pszText, size uiMost);
	void				GetReport(CChars* pszText);

protected:
	size				NumPlaces(const char* szSchematic);
	void				KillUnfound(void);
	void				AppendFault(SKicadSchemFault* psFault, CChars* pszText);
};


const char*	GetKicadSchemFaultName(EKicadSchemFault eFault);


#endif // __KICAD_SCHEM_FAULTS_H__

