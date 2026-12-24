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
#ifndef __CIRCUIT_TEST_H__
#define __CIRCUIT_TEST_H__
#include "BaseLib/ArrayChars.h"
#include "BaseLib/ArrayTemplate.h"
#include "BaseLib/XMLWriter.h"
#include "BaseLib/Markup.h"


//What a column's pins are driven high at unless it says.
#define CIRCUIT_TEST_VOLTS		3.3f

//How a cell that leaves its pins as they are is written in the file, where it can't be empty.
#define CIRCUIT_TEST_EMPTY_CELL	"."


//What a cell says of its pins.
enum ECircuitTestCell
{
	CTC_Same,  //Empty: driven as they were, or not, and not looked at.
	CTC_Drive,  //0 or 1, or a bus's value in hex: driven from here on.
	CTC_Expect,  //L or H, or = and a value, X for a digit that may be anything: let go of, and should be so.
	CTC_Floating,  //Z: let go of, and nothing should drive them.  A pull may.
	CTC_LetGo,  //X: let go of, and not looked at.
	CTC_Clock,  //C: changed, and changed back.
};


//A cell as it's read.  uiCare has the bits that are looked at.
struct SCircuitTestCell
{
	ECircuitTestCell	eCell;
	uint64				uiValue;
	uint64				uiCare;

	bool	Parse(const char* szCell, size uiPins, CChars* pszError);

protected:
	bool	ParseValue(const char* szValue, size uiPins, bool bAnyDigit);
};


//A pin by its name, or a bus of pins that differ only in a number, "A0..A15", the lowest numbered the least significant
//whichever way round it's written.  Those of a circuit in the test's have the path to it before them, "CPU/U3/A0..A15".
//It can be a part that a person works or reads instead, by its name (see CComponentView::NumPanelBits): a switch, 1 closed
//and 0 open, or a display, 1 for each segment that is lit.
struct SCircuitTestColumn
{
	CChars	szPins;
	float32	fVolts;  //They are driven high at this.

	void	Kill(void);
};


//What to do to the pins and what they should then be: a cell for each column, once the circuit has settled, or iTime
//after the row begins if that isn't 0.
struct SCircuitTestRow
{
	CArrayChars	aszCells;
	int64		iTime;
	CChars		szNote;

	void	Kill(void);
};


//What of a part a test can say is otherwise than it's drawn (see CComponentView::GetTestChange).
enum ECircuitTestChange
{
	CTC_None,
	CTC_Contents,
	CTC_ResetTime,
	CTC_DebounceTime,
};


//A part that is otherwise than it's drawn while the test runs, by its name after the path to it, "CPU/U3": a memory that holds
//another file, a reset supervisor that holds its reset for another time, or a switch debouncer that waits for another.
struct SCircuitTestPart
{
	CChars	szPath;
	CChars	szContents;  //Empty for a part that isn't a memory.
	int64	iResetTime;  //-1 for a part that isn't a reset supervisor.
	int64	iDebounceTime;  //-1 for a part that isn't a switch debouncer.

	void				Kill(void);
	ECircuitTestChange	GetChange(void);
	void				AppendText(CChars* pszDest);
};


//A table of what a circuit does, as a programmer's test of a 74 series chip.  Each row carries on from the one before.
//It's a circuit's by its type name in the file they're both in.
struct SCircuitTest
{
	CChars								szName;
	CChars								szCircuit;
	CArrayTemplate<SCircuitTestColumn>	asColumns;
	CArrayTemplate<SCircuitTestRow>		asRows;
	CArrayTemplate<SCircuitTestPart>	asParts;

	void				Init(const char* szName, const char* szCircuit);
	void				Init(SCircuitTest* psSource);
	void				Kill(void);

	SCircuitTestColumn*	AddColumn(const char* szPins, float32 fVolts = CIRCUIT_TEST_VOLTS);
	void				RemoveColumn(size uiIndex);
	SCircuitTestRow*	InsertRow(size uiIndex);
	SCircuitTestRow*	AddRow(const char* szCells, int64 iTime = 0, const char* szNote = "");
	void				RemoveRow(size uiIndex);
	void				SetCell(size uiRow, size uiColumn, const char* szCell);
	SCircuitTestPart*	FindPart(const char* szPath);
	bool				SetPart(const char* szPath, ECircuitTestChange eChange, const char* szText, CChars* pszReason);
	SCircuitTestPart*	AddPart(const char* szPath, const char* szContents, int64 iResetTime, int64 iDebounceTime = -1);
	void				ChangeFilePaths(const char* szDirectory, bool bRelative);

	void				SaveXML(CXMLWriter* pcWriter);
	bool				LoadXML(CMarkupTag* pcTag);
};


//The tests of a file (see SProjectFile), no two of one name.  They're of what the circuits are meant to do and not of the
//circuits, so a board that is converted again keeps them, and changing one doesn't count as editing it.
class CCircuitTests
{
protected:
	CArrayTemplate<SCircuitTest>	masTests;

public:
	void			Init(void);
	void			Kill(void);

	void			Set(SCircuitTest* psTest);
	bool			Remove(const char* szName);
	bool			Rename(const char* szName, const char* szNewName);
	void			Copy(CCircuitTests* pcSource);
	void			RenameCircuit(const char* szCircuit, const char* szNewCircuit);
	void			MoveCircuit(const char* szCircuit, CCircuitTests* pcTo);
	size			NumTests(void) const;
	SCircuitTest*	GetTest(size uiIndex);
	SCircuitTest*	FindTest(const char* szName);
	void			ChangeFilePaths(const char* szDirectory, bool bRelative);

	void			SaveXML(CXMLWriter* pcWriter);
	bool			LoadXML(CMarkupTag* pcTag);
};


void	GetCircuitTestPins(const char* szPins, CArrayChars* paszNames);
void	GroupCircuitTestPins(CArrayChars* paszNames, CArrayChars* paszColumns);


#endif // __CIRCUIT_TEST_H__

