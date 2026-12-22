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
#ifndef __KICAD_SCHEM_BOARDS_H__
#define __KICAD_SCHEM_BOARDS_H__
#include "BaseLib/Chars.h"
#include "BaseLib/ArrayChars.h"
#include "BaseLib/ArrayTemplate.h"
#include "BaseLib/ArrayTemplatePtr.h"
#include "BaseLib/Float64Vec2.h"
#include "BaseLib/MapStringTemplate.h"
#include "LogicimLib/ValueView.h"
#include "KicadSchemImportProgress.h"
#include "KicadSchemLogicimCounts.h"


class CJobs;
class CCircuitView;
class CCircuitViews;
class CCircuitFonts;
class CKicadPathVariables;
class CKicadSymbolLibraries;
class CKicadSchemLibSymbol;
class CFamilyVoltageConfigurationStore;


//The property (KiCad's field) of a board's symbol that names the board's own schematic, as
//"${_658_COMPUTER_}/Kicad/Computer/Audio/Audio Clock/Audio Clock.kicad_sch".  It's looked for on the symbol as it's
//drawn, then on the schematic's own copy of its library symbol, then on the symbol in its library, which may have
//been given the field since the schematic was drawn (see CKicadSchemLogicimConverter::GetBoardField).
#define KICAD_SCHEM_BOARD_SCHEMATIC_PROPERTY	"Schematic"

//The field of a board's symbol that says which of the board's connector pins its pins are, where the board isn't
//drawn so that they can be worked out (see CKicadSchemBoard::NumberPins): the connector pins in the order of the
//symbol's pins, pin 1 first, as runs of a connector's pins, "J2 1-9, J1 1-9, J3 8-1, J4 1".
#define KICAD_SCHEM_BOARD_PINOUT_PROPERTY		"Pinout"


//One of a board's connectors ("J1") and the circuit's pins its pins became, by the connector's pin numbers (see
//CKicadSchemLogicimConverter::AddBoardPins).  A pin on a supply's net, or on no net, has no circuit pin.  Two of the
//connector's pins on the same net share one.
//
//Each of its pins, with a circuit pin or not, has a place too: its number and where it's wired on the board's sheet,
//which is what numbers the pins of a board with several connectors (see CKicadSchemBoard::NumberPins).
class CKicadSchemBoardConnector
{
protected:
	CChars							mszReference;
	size							muiNumPins;
	CMapStringTemplate<CPinView*>	mcPins;  //By the connector's pin number.
	CArrayChars						maszPlaceNumbers;  //Each pin's number,
	CArrayTemplate<SFloat64Vec2>	masPlaces;  //and where it's wired, in KiCad's millimetres, Y down.

public:
	void			Init(const char* szReference, size uiNumPins);
	void			Kill(void);

	void			AddPin(const char* szNumber, CPinView* pcPin);
	CPinView*		GetPin(const char* szNumber);
	void			AddPlace(const char* szNumber, SFloat64Vec2* psPlace);

	const char*		GetReference(void) const;
	size			NumPins(void) const;
	size			NumPlaces(void) const;
	const char*		GetPlaceNumber(size uiIndex);
	SFloat64Vec2*	GetPlace(size uiIndex);
	bool			HasPlace(const char* szNumber);
};


//The most connectors with pins that a board's pins are numbered over as a DIP's, and how close two pins' places are
//to be in one column, in KiCad's millimetres (its grid is 1.27).
#define KICAD_SCHEM_BOARD_MAX_DIP_CONNECTORS	16
#define KICAD_SCHEM_BOARD_PLACE_TOLERANCE		0.01


//How the pins of the symbol a board is drawn as are its connectors' pins (see CKicadSchemBoard::NumberPins).
enum EKicadSchemBoardNumbering
{
	KSBN_None,  //Not worked out yet, or they can't be numbered.
	KSBN_Connector,  //One connector has as many pins as the symbol: a symbol's pin is the connector's with its number.
	KSBN_Dip,  //Several connectors' pins, numbered as a DIP's by where they're drawn.
	KSBN_Field,  //Several connectors' pins, in the order the symbol's Pinout field gives.
};


//A board's schematic, its netlist and the converter making its circuit of them, kept from when the circuit is built
//to when it's laid out.
struct SKicadSchemBoardConversion;


//A board made into a Logicim circuit from its own schematic, and its connectors.  Another board that has it drawn
//as a symbol joins the symbol's pins to the circuit's pins of the connector pins the symbol's pins stand for
//(GetSymbolPin), once the board's pins have been numbered for the symbol (NumberPins):
//
//- A connector with as many pins as the symbol is the symbol: its pins have the symbol's pins' numbers.  A board's
//  audio jack is a connector too, but its edge connector is the board's symbol.
//- If none has, the symbol's pins are over several connectors, as a board with a pin header down each side is drawn:
//  those whose pins add up to the symbol's, numbered as a DIP's pins are, anticlockwise from the top left of where
//  they're drawn on the board's sheet: down the left column, then up the right.  The boards are drawn so.  A connector
//  with no pins isn't counted (the boards draw their pin headers as connectors with none, beside the connectors with
//  pins), and the pins are numbered only if one set of connectors alone adds up and its pins are in two columns.
//
//
//A symbol with a Pinout field (KICAD_SCHEM_BOARD_PINOUT_PROPERTY) is numbered by it instead, whatever the connectors:
//for a board that isn't drawn as a DIP.  The field must name the board's connectors and pins they have, none twice,
//and as many as the symbol has pins.
//
//A board whose pins can't be numbered is drawn with none of its pins joined, rather than joined by a guess.
class CKicadSchemBoard
{
protected:
	CChars											mszSchematic;  //The schematic's full path.
	CCircuitView*									mpcCircuit;
	SKicadSchemBoardConversion*						mpsConversion;  //Until its circuit is laid out.
	CArrayTemplatePtr<CKicadSchemBoardConnector>	mapcConnectors;
	bool											mbConverting;
	bool											mbLaidOut;
	SKicadSchemLogicimCounts						msCounts;  //What converting it made.
	EKicadSchemBoardNumbering						meNumbering;
	size											muiNumbered;  //How many pins the symbol it's numbered for has.
	CChars											mszNumbered;  //The Pinout field it's numbered by, or empty.
	CArrayTemplatePtr<CKicadSchemBoardConnector>	mapcNumbered;  //The symbol's pin i + 1's connector (pin 1's alone, for KSBN_Connector),
	CArrayChars										maszNumbered;  //and its pin's number on it (KSBN_Dip, KSBN_Field).

public:
	void						Init(const char* szSchematic);
	void						Kill(void);

	CKicadSchemBoardConnector*	AddConnector(const char* szReference, size uiNumPins);
	CKicadSchemBoardConnector*	FindConnector(size uiNumSymbolPins);
	CKicadSchemBoardConnector*	FindConnector(const char* szReference, size uiLength);
	bool						NumberPins(size uiNumSymbolPins, const char* szPinout = NULL);
	CPinView*					GetSymbolPin(const char* szSymbolPinNumber);
	EKicadSchemBoardNumbering	GetNumbering(void) const;
	void						GetPinout(CChars* pszPinout);
	size						NumConnectors(void) const;

	void						SetCircuit(CCircuitView* pcCircuit);
	void						SetConversion(SKicadSchemBoardConversion* psConversion);
	SKicadSchemBoardConversion*	GetConversion(void) const;
	void						SetConverting(bool bConverting);
	void						SetLaidOut(void);
	void						SetCounts(SKicadSchemLogicimCounts* psCounts);

	const char*					GetSchematic(void) const;
	CCircuitView*				GetCircuit(void) const;
	bool						IsConverting(void) const;
	bool						IsLaidOut(void) const;
	SKicadSchemLogicimCounts*	GetCounts(void);

protected:
	bool						NumberDip(size uiNumSymbolPins);
	bool						NumberField(size uiNumSymbolPins, const char* szPinout);
	bool						AddNumbered(CKicadSchemBoardConnector* pcConnector, int32 iNumber);
};


//What the converter asks for the board a symbol stands for (see CKicadSchemLogicimConverter::AddBoard).
class CKicadSchemBoardSource
{
public:
	//The board made from the schematic, the symbol's Schematic property, which may use path variables and be
	//relative to the directory of the schematic it's drawn in.  NULL if it can't be made.
	virtual CKicadSchemBoard*		GetBoard(const char* szSchematic, const char* szDrawnIn) = 0;

	//The symbol in its library for one drawn in the schematic szDrawnIn, by its library id ("HCP65:Audio_Clock"): for
	//the fields the schematic's copy of it hasn't.  NULL if its library, or the symbol in it, isn't found.
	virtual CKicadSchemLibSymbol*	GetLibrarySymbol(const char* szLibraryId, const char* szDrawnIn) = 0;
};


//Imports a board's schematic into Logicim circuits with every board drawn on it (a symbol with a Schematic
//property), and every board drawn on those, each made once however many times it's drawn.  With symbol libraries
//(SetLibraries) a symbol whose schematic has no Schematic property for it has its library's.  Each board is a circuit
//named as its schematic's file ("Audio Clock"), with its connectors' pins as the circuit's pins, so each symbol drawn
//for it is an instance of it.  Boards are made before the boards that draw them; a board that draws itself, however
//far down, fails.
//
//An import is in two parts.  Begin builds every board's circuit (CKicadSchemLogicimConverter::Build), in that order,
//on the caller's thread: it is quick, and it is all of an import that asks the other circuits, the boards and the
//fonts for anything, or changes them.  Then each circuit is laid out (LayOut), which is nearly all of an import's time
//and reads and changes nothing but the circuit: with jobs (SetJobs) each board's is a job, so as many are laid out at
//once as the jobs have threads, and what's imported is the same whichever finishes first.  IsDone says when every one
//has been, and End waits for that and gives the top board's circuit.  Import is Begin and End.
//
//An import begun can be cancelled (Cancel): each circuit's layout stops at its next step (see
//CKicadSchemLogicimConverter), which is soon, and End gives no circuit, then or after.  What was made is in the
//circuits all the same, some of it not laid out: they, and the importer, are for whoever owns them to throw away.
//
//With jobs a board's layout steps are told (SetProgress) by the thread that lays it out, so several boards' steps
//come at once, from threads that aren't the caller's: what's told must be ready for that.
class CKicadSchemBoardImporter : public CKicadSchemBoardSource
{
protected:
	CCircuitViews*						mpcCircuits;
	CCircuitFonts*						mpcFonts;
	CKicadPathVariables*				mpcVariables;
	CKicadSymbolLibraries*				mpcLibraries;  //Where a symbol's own library is found, NULL for the schematics' copies alone.
	CFamilyVoltageConfigurationStore*	mpcFamilies;  //For the converters' estimates, NULL for their defaults.
	CArrayTemplatePtr<CKicadSchemBoard>	mapcBoards;
	CKicadSchemImportProgress*			mpcProgress;  //Told each board's steps, NULL for none.
	CJobs*								mpcJobs;  //What lays the circuits out, NULL for the caller's thread.
	CKicadSchemBoard*					mpcTop;  //The board Begin was given, NULL if it couldn't be built.
	int32								miLayingOut;  //Circuits given to be laid out that haven't been yet.  The jobs' threads count it down.
	int32								miStop;  //Not zero once the import is cancelled.  The jobs' threads read it.

public:
	void				Init(CCircuitViews* pcCircuits, CCircuitFonts* pcFonts, CKicadPathVariables* pcVariables);
	void				Kill(void);
	void				SetProgress(CKicadSchemImportProgress* pcProgress);
	void				SetJobs(CJobs* pcJobs);  //They outlive the import.
	void				SetFamilies(CFamilyVoltageConfigurationStore* pcFamilies);  //They outlive the import.
	void				SetLibraries(CKicadSymbolLibraries* pcLibraries);  //They outlive the import.

	CCircuitView*		Import(const char* szSchematic);
	bool				Begin(const char* szSchematic);
	bool				IsDone(void);
	void				Cancel(void);
	bool				IsCancelled(void);
	CCircuitView*		End(void);
	void				LaidOut(void);  //A job's: its circuit is laid out.
	CKicadSchemBoard*		GetBoard(const char* szSchematic, const char* szDrawnIn) override;
	CKicadSchemLibSymbol*	GetLibrarySymbol(const char* szLibraryId, const char* szDrawnIn) override;

	size				NumBoards(void) const;
	CKicadSchemBoard*	GetBoard(size uiIndex);
	CKicadSchemBoard*	GetBoardForCircuit(CCircuitView* pcCircuit);

protected:
	CKicadSchemBoard*	Convert(const char* szFullPath);
	void				GetTypeName(const char* szFullPath, CChars* pszTypeName);
};


#endif // __KICAD_SCHEM_BOARDS_H__
