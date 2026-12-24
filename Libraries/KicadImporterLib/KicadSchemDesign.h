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
#ifndef __KICAD_SCHEM_DESIGN_H__
#define __KICAD_SCHEM_DESIGN_H__
#include "BaseLib/Chars.h"
#include "BaseLib/ArrayChars.h"
#include "BaseLib/ArrayTemplate.h"
#include "BaseLib/ArrayTemplatePtr.h"
#include "BaseLib/UnionFind.h"
#include "KicadLib/KicadSchemFile.h"
#include "KicadLib/KicadSchemNetlist.h"
#include "KicadLib/KicadSchemSheetUse.h"
#include "KicadSchemBoards.h"


class CKicadPathVariables;
class CKicadSymbolLibraries;


//What a symbol is to the checks of a design, by its reference and its library symbol.
enum EKicadSchemPart
{
	KSP_Chip,  //IC or U.
	KSP_Resistor,  //R or RN.
	KSP_Capacitor,  //C or CN.
	KSP_Series,  //A ferrite bead, inductor or fuse, which passes a supply on: FB, L or F.
	KSP_Diode,  //D or LED.
	KSP_Transistor,  //Q.
	KSP_Switch,  //S or SW.
	KSP_NetTie,  //NT, whose nets are one.
	KSP_Nothing,  //A power symbol, a power flag, a test point, a mounting hole or a fiducial: it neither drives nor needs anything.
	KSP_Outside,  //A connector or anything else, which joins the design to what isn't known.
	KSP_Joined,  //A board's symbol, or the board's connector it stands for: the two are joined, and are no part themselves.
};


EKicadSchemPart	GetKicadSchemPart(CKicadSchemSymbol* pcSymbol, CKicadSchemLibSymbol* pcLibSymbol);


//A schematic as it's read: its netlist, and its connectors as a board's, for a symbol's pins to be numbered by.
struct SKicadSchemRead
{
	CChars				szPath;
	CKicadSchemFile		cFile;
	CKicadSchemNetlist	cNetlist;
	CKicadSchemBoard	cBoard;
	bool				bRead;

	void	Init(const char* szSchematic, CKicadSchemSheetUse* pcUse);
	void	InitEmpty(const char* szFilename);
	void	Kill(void);
	size	FindNet(CKicadSchemNet* pcNet);
};


//Schematics read once each, however many designs have them and however often.  A sheet is read for each use of it, as
//its references and values are the use's.
class CKicadSchemReads
{
protected:
	CKicadPathVariables*				mpcVariables;
	CKicadSymbolLibraries*				mpcLibraries;
	CArrayTemplatePtr<SKicadSchemRead>	mapsReads;

public:
	void					Init(CKicadPathVariables* pcVariables, CKicadSymbolLibraries* pcLibraries);
	void					Kill(void);

	SKicadSchemRead*		Get(const char* szSchematic);
	bool					ResolvePath(const char* szPath, const char* szDrawnIn, CChars* pszFullPath);
	//noinspection DataClump: a symbol's field, its own or its library symbol's, is found with these three.
	const char*				GetField(CKicadSchemSymbol* pcSymbol, CKicadSchemLibSymbol* pcLibSymbol, const char* szName, const char* szDrawnIn);
};


//Boards plugged together, as a LogiCim project has them (see CPlugView): each board by its name there and its schematic,
//and each plug by the two boards' names and the references of the connectors that meet, whose pins of the same number are
//joined.
struct SKicadSchemMachine
{
	CChars		szFile;  //The project's.
	CArrayChars	aszBoards;
	CArrayChars	aszSchematics;  //Each of aszBoards'.
	CArrayChars	aaszPlugBoards[2];  //Each plug's first and second board,
	CArrayChars	aaszPlugConnectors[2];  //and their connectors.

	void	Init(const char* szProject);
	void	Kill(void);
	void	AddBoard(const char* szName, const char* szSchematic);
	void	AddPlug(const char* szBoard1, const char* szConnector1, const char* szBoard2, const char* szConnector2);
};


typedef CArrayTemplate<SKicadSchemMachine>	CArrayKicadSchemMachine;


//A schematic at one place in a design: the design's own, a board drawn on another place or in a machine, or a sheet drawn
//on one.  A machine's own place has a schematic with nothing in it.
struct SKicadSchemPlace
{
	CChars					szPath;  //The boards' references and the sheets' names down to it, "B3/B2", empty for the design's own.
	SKicadSchemRead*		psRead;
	CKicadSchemSheetUse		cUse;
	bool					bSheet;
	size					uiParent;  //The place it's drawn on, ARRAY_ELEMENT_NOT_FOUND for the design's own.
	size					uiBoard;  //The place of the board it's a sheet of, itself for a board.
	size					uiFirstNet;  //Its nets among the design's before they're joined.
	CArrayChars				aszJoined;  //The references of its connectors that the symbol it's drawn as stands for.

	void		Init(void);
	void		Kill(void);
	bool		IsSheet(void) const;
	const char*	GetSchematic(void) const;
};


//A pin of a symbol at a place.  A pin all the units of a symbol have is one pin.
struct SKicadSchemDesignPin
{
	size					uiPlace;
	size					uiNet;  //The design's.
	CKicadSchemNet*			pcNet;  //The schematic's.
	CKicadSchemSymbol*		pcSymbol;
	CKicadSchemLibSymbol*	pcLibSymbol;
	CKicadSchemLibPin*		pcPin;
	EKicadSchemPart			ePart;
};


//Where a pin of a symbol that stands for a board is joined to the board, or a connector's to the one plugged into it.
struct SKicadSchemJoin
{
	SKicadSchemDesignPin	sPin;  //KSP_Joined.  Its uiNet is the design's.
	size					uiOther;  //The place it's joined to,
	CKicadSchemNet*			pcOtherNet;  //and the net there, NULL if the pin is on nothing.
};


//A resistor, or one of a network's: the nets of its two ends.
struct SKicadSchemDesignResistor
{
	size				uiPlace;
	CKicadSchemSymbol*	pcSymbol;
	size				auiNets[2];
	bool				bBussed;  //It has an end that is all the network's.
	float64				fOhms;  //NaN if its value can't be read.
};


//A net of the design: nets of its places' schematics that are joined, and their pins, which are together in the
//design's.  The pins that only join two places aren't among them.
struct SKicadSchemDesignNet
{
	size				uiFirstPin;
	size				uiNumPins;
	CArrayTemplatePtr<CKicadSchemNet>	apcNets;
	CArrayTemplate<size>				auiPlaces;  //Each of apcNets' place.
};


//A schematic with every board and sheet drawn on it, and on those, however far down, read straight from KiCad's files,
//with their nets joined as the wires join them: a board's connector to the pins of the symbol it's drawn as (see
//CKicadSchemBoard::NumberPins), a sheet's hierarchical labels to its pins and its global names to its board's.  Unlike
//the circuit the schematic is converted to, nothing is joined because its name is a supply's, and every pin has its
//number.  It's what the checks of the wiring read.
//
//Or a machine: boards plugged together, each a place of its own.
//
//A board that can't be read, or whose pins can't be numbered, is left as a symbol, whose pins join what isn't known.
class CKicadSchemDesign
{
protected:
	CKicadSchemReads*						mpcReads;
	CArrayTemplatePtr<SKicadSchemPlace>		mapsPlaces;
	CArrayTemplatePtr<SKicadSchemRead>		mapsSheets;  //The sheets', read for their one use, and a machine's.
	CUnionFind								mcParents;
	CArrayTemplate<SKicadSchemDesignPin>	masPins;
	CArrayTemplate<SKicadSchemDesignNet>	masNets;
	CArrayTemplate<SKicadSchemJoin>			masJoins;
	CArrayTemplate<SKicadSchemDesignResistor>	masResistors;
	CArrayTemplate<size>					mauiNets;  //The design's net that each of the places' nets is in.

public:
	void					Init(CKicadSchemReads* pcReads);
	void					Kill(void);

	bool					Build(const char* szSchematic);
	bool					Build(SKicadSchemMachine* psMachine);

	const char*				GetSchematic(void);
	size					NumPlaces(void) const;
	SKicadSchemPlace*		GetPlace(size uiIndex);
	size					NumNets(void) const;
	SKicadSchemDesignNet*	GetNet(size uiIndex);
	size					NumPins(void);
	SKicadSchemDesignPin*	GetNetPin(size uiNet, size uiIndex);
	size					NumJoins(void);
	SKicadSchemJoin*		GetJoin(size uiIndex);
	size					NumResistors(void);
	SKicadSchemDesignResistor*	GetResistor(size uiIndex);
	size					FindNet(size uiPlace, CKicadSchemNet* pcNet);
	void					AppendPin(SKicadSchemDesignPin* psPin, size uiFromPlace, CChars* pszText);
	void					JoinAcross(EKicadSchemPart* aeParts, size uiNumParts, CUnionFind* pcGroups);

protected:
	size					AddPlace(SKicadSchemRead* psRead, const char* szName, size uiParent, CKicadSchemSheet* pcSheet);
	void					AddBoards(size uiPlace);
	void					AddBoard(size uiPlace, CKicadSchemSymbol* pcSymbol, CKicadSchemLibSymbol* pcLibSymbol);
	void					AddSheet(size uiPlace, CKicadSchemSheet* pcSheet);
	void					JoinSheet(size uiPlace, size uiSheet, CKicadSchemSheet* pcSheet);
	void					JoinPlug(size uiPlace1, const char* szConnector1, size uiPlace2, const char* szConnector2);
	void					JoinNets(size uiPlace1, CKicadSchemNet* pcNet1, size uiPlace2, CKicadSchemNet* pcNet2);
	void					AddPins(size uiPlace, size uiFirstPin);
	bool					IsDrawnIn(size uiPlace, const char* szSchematic);
	void					AddJoin(SKicadSchemDesignPin* psPin, size uiOther, CKicadSchemNet* pcOtherNet);
	void					MakeNets(void);
	void					FindResistors(void);
};


int	CompareKicadSchemPinSymbols(const void* pvPin1, const void* pvPin2);


#endif // __KICAD_SCHEM_DESIGN_H__

