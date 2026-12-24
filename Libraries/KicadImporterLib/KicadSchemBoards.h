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
#include "BaseLib/ArrayInt.h"
#include "BaseLib/ArrayTemplate.h"
#include "BaseLib/ArrayTemplatePtr.h"
#include "BaseLib/Float64Vec2.h"
#include "BaseLib/HashMapString.h"
#include "LogicimLib/ValueView.h"
#include "LogicimLib/CircuitSource.h"
#include "LogicimLib/ProjectFile.h"
#include "KicadSchemImportProgress.h"
#include "KicadSchemLogicimCounts.h"


class CJobs;
class CCircuitView;
class CCircuitViews;
class CCircuitFonts;
class CKicadPathVariables;
class CKicadSymbolLibraries;
class CKicadSchemLibSymbol;
class CKicadSchemSheet;
class CKicadSchemSheetUse;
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

//The field of a memory's symbol that names the file of its contents, a flash's program, as Schematic names a schematic:
//"../../../OpcodeLED/Output/JKPNML_0.bin".  The bytes from address zero.
#define KICAD_SCHEM_CONTENTS_PROPERTY			"Contents"


//One of a board's connectors, "J1" (see CCircuitConnector), and the circuit's pins its pins became, by the connector's
//pin numbers (see CKicadSchemLogicimConverter::AddBoardPins).  A pin on a supply's net, or on no net, has no circuit pin:
//its supply is known by its name (GetSupply).
//Two of the connector's pins on the same net share one.
//
//Each of its pins, with a circuit pin or not, has a place too, which is what numbers the pins of a board with several
//connectors (see CKicadSchemBoard::NumberPins).
class CKicadSchemBoardConnector : public CCircuitConnector
{
protected:
	CHashMapString<CPinView*>	mcPins;  //By the connector's pin number.

public:
	void		Init(const char* szReference, size uiNumPins);
	void		Kill(void);

	void		AddPin(const char* szNumber, CPinView* pcPin);
	CPinView*	GetPin(const char* szNumber);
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


//Why a board drawn on a board isn't whole in what an import made (see CKicadSchemBoardImporter::NumFaults).  A
//board's symbol is known without its Schematic field by its reference, B and a number, which every board's symbol in
//the HCP65's libraries has and nothing else has.  A pin of a board that is on a supply, or on nothing, has no circuit
//pin and isn't joined: that is no fault.  A chip's units are one fault.
enum EKicadSchemBoardFault
{
	KSBF_NoSchematic,  //A board's symbol with no Schematic field, on it or in its library: a placeholder.
	KSBF_NoLibrary,  //A board's symbol with no Schematic field on it, whose library wasn't found to ask: a placeholder.
	KSBF_NoFile,  //Its schematic isn't there, or couldn't be read or made a circuit of: a placeholder.
	KSBF_OnItself,  //Its schematic is one it's drawn in, however far up: a placeholder.
	KSBF_File,  //Its LogiCim file couldn't be read, includes the board it's drawn on, or wasn't converted from KiCad: a placeholder.
	KSBF_NoConnector,  //Its board has no connector: a placeholder.
	KSBF_NotNumbered,  //Its board's connectors don't fit its pins by any rule: none of its pins is joined.
	KSBF_Pinout,  //Its Pinout field doesn't fit its board's connectors: none of its pins is joined.
	KSBF_NoTimings,  //Not a board: a 74 series chip of a family there are no timings for, which has LVC's.
	KSBF_NoContents,  //Not a board: a flash with no Contents field, which reads $FF, or a memory whose contents' file isn't there.
	KSBF_NoSheet,  //Not a board: a sheet whose file isn't there, couldn't be read, or is one it's drawn in: left out.
	KSBF_SheetPin,  //Not a board: a sheet's pin that's a bus's, or that no hierarchical label in the sheet has the name of.
	KSBF_Count
};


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
//The board's circuit is in a file (GetFile): one that was there already, which it's then as it is in, or the one it is
//being converted to (IsConverted).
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
	bool											mbSheet;  //It's a sheet, for the one place it's drawn in.
	CKicadSchemSheetUse*							mpcSheetUse;  //While it's converting, which use of its schematic it is.
	bool											mbLaidOut;  //Its pins are where they stay: placed, or kept (SetKeepsPins).
	bool											mbPlaced;  //A symbol of it placed its pins in this import.
	bool											mbConverted;
	SProjectFile*									mpsFile;  //The one its circuit is in.
	EKicadSchemBoardFault							meFault;  //Why it has no circuit.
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
	CKicadSchemBoardConnector*	GetSymbolConnector(const char* szSymbolPinNumber, const char** pszNumber);
	EKicadSchemBoardNumbering	GetNumbering(void) const;
	void						GetPinout(CChars* pszPinout);
	void						GetConnectorsText(CChars* pszText);
	size						NumConnectors(void) const;

	void						SetCircuit(CCircuitView* pcCircuit);
	void						SetConversion(SKicadSchemBoardConversion* psConversion);
	SKicadSchemBoardConversion*	GetConversion(void) const;
	void						SetConverting(bool bConverting);
	void						SetSheetUse(CKicadSchemSheetUse* pcSheetUse);
	void						SetSheet(void);
	void						SetLaidOut(void);
	void						SetKeepsPins(void);
	void						SetConverted(void);
	void						SetFile(SProjectFile* psFile);
	void						SetFault(EKicadSchemBoardFault eFault);
	void						SetCounts(SKicadSchemLogicimCounts* psCounts);

	const char*					GetSchematic(void) const;
	CCircuitView*				GetCircuit(void) const;
	bool						IsConverting(void) const;
	bool						IsSheet(void) const;
	CKicadSchemSheetUse*		GetSheetUse(void) const;
	bool						IsLaidOut(void) const;
	bool						IsPlaced(void) const;
	bool						IsConverted(void) const;
	SProjectFile*				GetFile(void) const;
	EKicadSchemBoardFault		GetFault(void) const;
	CKicadSchemBoardConnector*	GetConnector(size uiIndex);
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
	//relative to the directory of the schematic it's drawn in.  NULL if it can't be made, and why in peFault.
	virtual CKicadSchemBoard*		GetBoard(const char* szSchematic, const char* szDrawnIn, EKicadSchemBoardFault* peFault) = 0;

	//The circuit of a sheet drawn on the board pcDrawnIn, made for that sheet alone: a schematic drawn as three sheets
	//is three circuits, as each has its own references and values (see CKicadSchemSheetUse).  NULL if it can't be made.
	virtual CKicadSchemBoard*		GetSheet(CKicadSchemSheet* pcSheet, CKicadSchemBoard* pcDrawnIn) = 0;

	//The symbol in its library for one drawn in the schematic szDrawnIn, by its library id ("HCP65:Audio_Clock"): for
	//the fields the schematic's copy of it hasn't.  NULL if its library, or the symbol in it, isn't found; then
	//pszNotFound, if given, is how its library failed ("isn't in a symbol library table"), or NULL where there was no
	//library to ask.
	virtual CKicadSchemLibSymbol*	GetLibrarySymbol(const char* szLibraryId, const char* szDrawnIn, const char** pszNotFound = NULL) = 0;

	//The board's symbol with the reference, drawn in the schematic szDrawnIn, isn't whole in what's made, and why.
	//szDetail, which may be NULL, is what it was that didn't fit.
	virtual void					AddFault(EKicadSchemBoardFault eFault, const char* szDrawnIn, const char* szReference, const char* szLibraryId, const char* szDetail) = 0;

	//The full path of a file a symbol's field names, found as a board's schematic is.  False, with nothing to kill, if it
	//uses a path variable that isn't set.
	virtual bool					ResolvePath(const char* szPath, const char* szDrawnIn, CChars* pszFullPath) = 0;
};


//Imports a board's schematic into Logicim circuits with every board drawn on it (a symbol with a Schematic
//property), and every board drawn on those, each made once however many times it's drawn.  With symbol libraries
//(SetLibraries) a symbol whose schematic has no Schematic property for it has its library's.  Each board is a circuit
//named as its schematic's file ("Audio Clock"), with its connectors' pins as the circuit's pins, so each symbol drawn
//for it is an instance of it.  Boards are made before the boards that draw them; a board that draws itself, however
//far down, fails.
//
//A hierarchical sheet is made as a board is, but once for each sheet that draws its file, and named as the sheet
//("Left Opcode"), with its hierarchical labels as the circuit's pins (GetSheet).
//
//With files (SetFiles) each board whose schematic is under a Kicad folder has a LogiCim file of its own, by where the
//schematic is (GetKicadSchemBoardFile), which the board that draws it includes.  One that is there already isn't
//converted: it's used as it is, and nothing is said of what it isn't whole in.  Without files, and for a schematic
//somewhere else, a board's circuit is in the file of the board that draws it, as a sheet's always is.  Nothing is written:
//saving the project does that.  Begin given files as well as schematics converts each of them again, whether its file is
//there or not, and the boards they draw as before.  With files, one converted to is told what from (SProjectFile::sSource).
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
//
//What an import couldn't make whole is kept: each board's symbol left a placeholder, and each drawn with none of its
//pins joined, with why (NumFaults, GetFault, GetFaultText, and GetFaultsText for all of them as text).  They are all
//known once Begin returns, as they come of building the circuits, so a cancelled import has them too.
class CKicadSchemBoardImporter : public CKicadSchemBoardSource
{
protected:
	CCircuitViews*						mpcCircuits;
	CCircuitFonts*						mpcFonts;
	CKicadPathVariables*				mpcVariables;
	CKicadSymbolLibraries*				mpcLibraries;  //Where a symbol's own library is found, NULL for the schematics' copies alone.
	CFamilyVoltageConfigurationStore*	mpcFamilies;  //For the converters' estimates, NULL for their defaults.
	CArrayTemplatePtr<CKicadSchemBoard>	mapcBoards;
	CArrayInt							maiFaults;  //Each fault's EKicadSchemBoardFault,
	CArrayChars							maszFaults;  //and its symbol, where it's drawn and what didn't fit.
	CKicadSchemImportProgress*			mpcProgress;  //Told each board's steps, NULL for none.
	CJobs*								mpcJobs;  //What lays the circuits out, NULL for the caller's thread.
	CKicadSchemBoard*					mpcTop;  //The board Begin was given, NULL if it couldn't be built.
	int32								miLayingOut;  //Circuits given to be laid out that haven't been yet.  The jobs' threads count it down.
	bool								mbFiles;  //Boards have files of their own.
	CArrayChars							maszSchematics;  //Those Begin was given to convert,
	CArrayChars							maszFiles;  //and the file each is to be converted to, empty for the project's own.
	CChars								mszProjectFile;  //The file the project will be saved in, empty if it isn't known.
	int32								miStop;  //Not zero once the import is cancelled.  The jobs' threads read it.

public:
	void				Init(CCircuitViews* pcCircuits, CCircuitFonts* pcFonts, CKicadPathVariables* pcVariables);
	void				Kill(void);
	void				SetProgress(CKicadSchemImportProgress* pcProgress);
	void				SetJobs(CJobs* pcJobs);  //They outlive the import.
	void				SetFamilies(CFamilyVoltageConfigurationStore* pcFamilies);  //They outlive the import.
	void				SetLibraries(CKicadSymbolLibraries* pcLibraries);  //They outlive the import.

	CCircuitView*		Import(const char* szSchematic);
	void				SetFiles(void);
	bool				Begin(const char* szSchematic);
	bool				Begin(CArrayChars* paszSchematics, CArrayChars* paszFiles);
	void				GetConvertedFiles(CArrayProjectFilePtr* papsFiles);
	bool				IsDone(void);
	void				Cancel(void);
	bool				IsCancelled(void);
	CCircuitView*		End(void);
	void				LaidOut(void);  //A job's: its circuit is laid out.
	CKicadSchemBoard*		GetBoard(const char* szSchematic, const char* szDrawnIn, EKicadSchemBoardFault* peFault) override;
	CKicadSchemBoard*		GetSheet(CKicadSchemSheet* pcSheet, CKicadSchemBoard* pcDrawnIn) override;
	CKicadSchemLibSymbol*	GetLibrarySymbol(const char* szLibraryId, const char* szDrawnIn, const char** pszNotFound = NULL) override;
	void					AddFault(EKicadSchemBoardFault eFault, const char* szDrawnIn, const char* szReference, const char* szLibraryId, const char* szDetail) override;
	bool					ResolvePath(const char* szPath, const char* szDrawnIn, CChars* pszFullPath) override;

	size				NumBoards(void) const;
	CKicadSchemBoard*	GetBoard(size uiIndex);
	CKicadSchemBoard*	GetBoardForCircuit(CCircuitView* pcCircuit);

	size					NumFaults(void) const;
	size					NumFaults(EKicadSchemBoardFault eFault);
	EKicadSchemBoardFault	GetFault(size uiIndex);
	const char*				GetFaultText(size uiIndex);
	void					GetFaultsText(CChars* pszText, size uiMostOfEach);

protected:
	bool				BuildAndLayOut(void);
	CKicadSchemBoard*	Convert(const char* szFullPath, CKicadSchemSheet* pcSheet, CKicadSchemBoard* pcDrawnIn, SProjectFile* psFile);
	CKicadSchemBoard*	LoadBoard(const char* szSchematic, const char* szFile, SProjectFile* psInto, EKicadSchemBoardFault* peFault);
	void				ConvertMissingIncludes(const char* szFile);
	bool				GetFile(const char* szSchematic, CChars* pszFile, bool* pbConvert);
	CKicadSchemBoard*	GetConverting(void);
	void				FinishFiles(void);
	void				GetTypeName(const char* szFullPath, const char* szSheetName, SProjectFile* psFile, CChars* pszTypeName);
};


#endif // __KICAD_SCHEM_BOARDS_H__
