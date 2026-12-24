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
#include <ctype.h>
#include "BaseLib/ArrayRecords.h"
#include "BaseLib/Logger.h"
#include "BaseLib/StringHelper.h"
#include "MicroprocessorLib/LongTime.h"
#include "ProjectFile.h"
#include "Radix.h"
#include "CircuitTest.h"


//////////////////////////////////////////////////////////////////////////
//
// The names of a column's pins, the least significant first, into an
// initialised array: one, or each of a bus's.
//
//////////////////////////////////////////////////////////////////////////
void GetCircuitTestPins(const char* szPins, CArrayChars* paszNames)
{
	const char*	szDots;
	const char*	szLast;
	CChars		szFirst;
	CChars		szPin;
	size		uiPrefix;
	size		uiFirstEnd;
	size		uiLastEnd;
	size		uiFirst;
	size		uiLast;
	size		i;

	szDots = strstr(szPins, "..");
	if (szDots == NULL)
	{
		paszNames->Add(szPins);
		return;
	}

	szFirst.Init(szPins, 0, (size)(szDots - szPins));
	szLast = &szDots[2];
	uiPrefix = 0;
	while ((szFirst.Text()[uiPrefix] != '\0') && (szFirst.Text()[uiPrefix] == szLast[uiPrefix]))
	{
		uiPrefix++;
	}
	while ((uiPrefix > 0) && isdigit((uint8)szLast[uiPrefix - 1]))
	{
		uiPrefix--;
	}
	uiFirstEnd = uiPrefix;
	while (isdigit((uint8)szFirst.Text()[uiFirstEnd]))
	{
		uiFirstEnd++;
	}
	uiLastEnd = uiPrefix;
	while (isdigit((uint8)szLast[uiLastEnd]))
	{
		uiLastEnd++;
	}
	uiFirst = (size)atoi(&szFirst.Text()[uiPrefix]);
	uiLast = (size)atoi(&szLast[uiPrefix]);
	if (uiLast < uiFirst)
	{
		i = uiFirst;
		uiFirst = uiLast;
		uiLast = i;
	}
	//noinspection HelperBypassed: compares names, not paths, which IsSamePath compares as the system does.
	if ((uiFirstEnd == uiPrefix) || (uiLastEnd == uiPrefix) || (StringCompare(&szFirst.Text()[uiFirstEnd], &szLast[uiLastEnd]) != 0) || (uiLast - uiFirst >= RADIX_MAX_BIT_WIDTH))
	{
		paszNames->Add(szPins);
		szFirst.Kill();
		return;
	}
	for (i = uiFirst; i <= uiLast; i++)
	{
		szPin.Init(szLast, 0, uiPrefix);
		szPin.Append(i);
		szPin.Append(&szLast[uiLastEnd]);
		paszNames->Add(szPin.Text());
		szPin.Kill();
	}
	szFirst.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Where the last number in the name is.  False if it has none after a first
// letter, or is written with a 0 before it.
//
//////////////////////////////////////////////////////////////////////////
static bool FindPinNumber(const char* szName, size* puiStart, size* puiEnd)
{
	size	uiStart;
	size	uiEnd;

	uiEnd = strlen(szName);
	while ((uiEnd > 0) && !isdigit((uint8)szName[uiEnd - 1]))
	{
		uiEnd--;
	}
	uiStart = uiEnd;
	while ((uiStart > 0) && isdigit((uint8)szName[uiStart - 1]))
	{
		uiStart--;
	}
	*puiStart = uiStart;
	*puiEnd = uiEnd;
	return (uiStart > 0) && (uiEnd > uiStart) && ((szName[uiStart] != '0') || (uiEnd == uiStart + 1));
}


//////////////////////////////////////////////////////////////////////////
//
// The name with another number, where FindPinNumber found it.
//
//////////////////////////////////////////////////////////////////////////
static void AppendNumberedPin(CChars* pszDest, const char* szName, size uiStart, size uiEnd, size uiNumber)
{
	pszDest->AppendSubString(szName, uiStart);
	pszDest->Append(uiNumber);
	pszDest->Append(&szName[uiEnd]);
}


//////////////////////////////////////////////////////////////////////////
//
// Which of the names has the other number, ARRAY_ELEMENT_NOT_FOUND if none.
//
//////////////////////////////////////////////////////////////////////////
static size FindNumberedPin(CArrayChars* paszNames, const char* szName, size uiStart, size uiEnd, size uiNumber)
{
	CChars	szPin;
	size	uiIndex;

	szPin.Init();
	AppendNumberedPin(&szPin, szName, uiStart, uiEnd, uiNumber);
	uiIndex = paszNames->GetIndex(szPin.Text());
	szPin.Kill();
	return uiIndex;
}


//////////////////////////////////////////////////////////////////////////
//
// The columns that have a pin for every name: a bus of those that differ
// only in a number, with none left out between, where the first of them is,
// and one for each of the rest.
//
//////////////////////////////////////////////////////////////////////////
void GroupCircuitTestPins(CArrayChars* paszNames, CArrayChars* paszColumns)
{
	CArrayChars	aszLeft;
	CChars		szName;
	CChars*		pszColumn;
	size		uiStart;
	size		uiEnd;
	size		uiFirst;
	size		uiLast;
	size		i;

	aszLeft.Init(paszNames);
	while (aszLeft.NumElements() > 0)
	{
		szName.Init(aszLeft.GetText(0));
		uiFirst = 0;
		uiLast = 0;
		if (FindPinNumber(szName.Text(), &uiStart, &uiEnd))
		{
			uiFirst = (size)atoi(&szName.Text()[uiStart]);
			uiLast = uiFirst;
			while ((uiFirst > 0) && (FindNumberedPin(&aszLeft, szName.Text(), uiStart, uiEnd, uiFirst - 1) != ARRAY_ELEMENT_NOT_FOUND))
			{
				uiFirst--;
			}
			while (FindNumberedPin(&aszLeft, szName.Text(), uiStart, uiEnd, uiLast + 1) != ARRAY_ELEMENT_NOT_FOUND)
			{
				uiLast++;
			}
			uiLast = (uiLast - uiFirst < RADIX_MAX_BIT_WIDTH) ? uiLast : uiFirst + RADIX_MAX_BIT_WIDTH - 1;
		}
		if (uiFirst == uiLast)
		{
			paszColumns->Add(szName.Text());
			aszLeft.Remove((size)0);
		}
		else
		{
			pszColumn = paszColumns->Add("");
			AppendNumberedPin(pszColumn, szName.Text(), uiStart, uiEnd, uiFirst);
			pszColumn->Append("..");
			AppendNumberedPin(pszColumn, szName.Text(), uiStart, uiEnd, uiLast);
			for (i = uiFirst; i <= uiLast; i++)
			{
				aszLeft.Remove(FindNumberedPin(&aszLeft, szName.Text(), uiStart, uiEnd, i));
			}
		}
		szName.Kill();
	}
	aszLeft.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The hex digits of a value that fits on the pins.  With bAnyDigit a digit
// may be X, whose bits aren't cared about.
//
//////////////////////////////////////////////////////////////////////////
bool SCircuitTestCell::ParseValue(const char* szValue, size uiPins, bool bAnyDigit)
{
	size	uiDigit;
	uint64	uiAll;
	bool	bAny;
	size	i;

	uiAll = (uiPins < 64) ? (1ULL << uiPins) - 1 : ~0ULL;
	uiValue = 0;
	uiCare = 0;
	for (i = 0; szValue[i] != '\0'; i++)
	{
		bAny = bAnyDigit && ((szValue[i] == 'X') || (szValue[i] == 'x'));
		uiDigit = bAny ? 0 : GetCharHex(szValue[i]);
		if ((uiDigit == MAX_SIZE) || (i >= (uiPins + 3) / 4))
		{
			return false;
		}
		uiValue = (uiValue << 4) | uiDigit;
		uiCare = (uiCare << 4) | (bAny ? 0 : 0xF);
	}
	if ((i == 0) || ((uiValue & ~uiAll) != 0))
	{
		return false;
	}
	//Digits that aren't written are 0.
	uiCare |= (i < 16) ? ~0ULL << (4 * i) : 0;
	uiCare &= uiAll;
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// What the text says of so many pins.  False, with why appended to
// pszError, if it says nothing.
//
//////////////////////////////////////////////////////////////////////////
bool SCircuitTestCell::Parse(const char* szCell, size uiPins, CChars* pszError)
{
	bool	bResult;

	eCell = CTC_Same;
	uiValue = 0;
	uiCare = 0;
	//noinspection HelperBypassed: compares cells, not paths, which IsSamePath compares as the system does.
	if (StrEmpty(szCell) || (StringCompare(szCell, CIRCUIT_TEST_EMPTY_CELL) == 0))
	{
		return true;
	}

	if (StringInsensitiveCompare(szCell, "Z") == 0)
	{
		eCell = CTC_Floating;
		return true;
	}
	if (StringInsensitiveCompare(szCell, "X") == 0)
	{
		eCell = CTC_LetGo;
		return true;
	}
	if (uiPins == 1)
	{
		uiCare = 1;
		if (StringInsensitiveCompare(szCell, "C") == 0)
		{
			eCell = CTC_Clock;
			return true;
		}
		if ((StringInsensitiveCompare(szCell, "L") == 0) || (StringInsensitiveCompare(szCell, "H") == 0))
		{
			eCell = CTC_Expect;
			uiValue = (StringInsensitiveCompare(szCell, "H") == 0) ? 1 : 0;
			return true;
		}
	}
	eCell = (szCell[0] == '=') ? CTC_Expect : CTC_Drive;
	bResult = ParseValue((eCell == CTC_Expect) ? &szCell[1] : szCell, uiPins, eCell == CTC_Expect);
	if (!bResult)
	{
		eCell = CTC_Same;
		pszError->Append(szCell);
		pszError->Append((uiPins == 1) ? " isn't 0, 1, L, H, Z, X or C" : " isn't a value in hex for ");
		if (uiPins > 1)
		{
			pszError->Append(uiPins);
			pszError->Append(" pins, nor one after an =, Z or X");
		}
	}
	return bResult;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void SCircuitTestColumn::Kill(void) { szPins.Kill(); }


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void SCircuitTestRow::Kill(void)
{
	szNote.Kill();
	aszCells.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void SCircuitTestPart::Kill(void)
{
	szContents.Kill();
	szPath.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
ECircuitTestChange SCircuitTestPart::GetChange(void)
{
	if (!szContents.Empty())
	{
		return CTC_Contents;
	}
	return (iResetTime >= 0) ? CTC_ResetTime : CTC_DebounceTime;
}


//////////////////////////////////////////////////////////////////////////
//
// Its file, or its time in nanoseconds, as SetPart takes it.
//
//////////////////////////////////////////////////////////////////////////
void SCircuitTestPart::AppendText(CChars* pszDest)
{
	switch (GetChange())
	{
		case CTC_Contents:	pszDest->Append(&szContents); break;
		case CTC_ResetTime:	pszDest->Append(TimeToNanoseconds(iResetTime)); break;
		default:			pszDest->Append(TimeToNanoseconds(iDebounceTime)); break;
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void SCircuitTest::Init(const char* szTheName, const char* szTheCircuit)
{
	szName.Init(szTheName);
	szCircuit.Init(szTheCircuit);
	asColumns.Init();
	asRows.Init();
	asParts.Init();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void SCircuitTest::Init(SCircuitTest* psSource)
{
	SCircuitTestRow*	psFrom;
	SCircuitTestRow*	psRow;
	size				i;
	size				j;

	Init(psSource->szName.Text(), psSource->szCircuit.Text());
	for (i = 0; i < psSource->asColumns.NumElements(); i++)
	{
		AddColumn(psSource->asColumns.Get(i)->szPins.Text(), psSource->asColumns.Get(i)->fVolts);
	}
	for (i = 0; i < psSource->asRows.NumElements(); i++)
	{
		psFrom = psSource->asRows.Get(i);
		psRow = InsertRow(i);
		psRow->iTime = psFrom->iTime;
		psRow->szNote.Set(psFrom->szNote.Text());
		for (j = 0; j < asColumns.NumElements(); j++)
		{
			SetCell(i, j, psFrom->aszCells.GetText(j));
		}
	}
	for (i = 0; i < psSource->asParts.NumElements(); i++)
	{
		AddPart(psSource->asParts.Get(i)->szPath.Text(), psSource->asParts.Get(i)->szContents.Text(), psSource->asParts.Get(i)->iResetTime, psSource->asParts.Get(i)->iDebounceTime);
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void SCircuitTest::Kill(void)
{
	KillRecords(&asParts);
	KillRecords(&asRows);
	KillRecords(&asColumns);
	szCircuit.Kill();
	szName.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Every row has an empty cell in it.
//
//////////////////////////////////////////////////////////////////////////
SCircuitTestColumn* SCircuitTest::AddColumn(const char* szPins, float32 fVolts)
{
	SCircuitTestColumn*	psColumn;
	size				i;

	psColumn = asColumns.Add();
	psColumn->szPins.Init(szPins);
	psColumn->fVolts = fVolts;
	for (i = 0; i < asRows.NumElements(); i++)
	{
		asRows.Get(i)->aszCells.Add("");
	}
	return psColumn;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void SCircuitTest::RemoveColumn(size uiIndex)
{
	size	i;

	asColumns.Get(uiIndex)->Kill();
	asColumns.RemoveAt(uiIndex);
	for (i = 0; i < asRows.NumElements(); i++)
	{
		asRows.Get(i)->aszCells.Remove(uiIndex);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// A row of empty cells before that of uiIndex, or after the last.
//
//////////////////////////////////////////////////////////////////////////
SCircuitTestRow* SCircuitTest::InsertRow(size uiIndex)
{
	SCircuitTestRow*	psRow;
	size				i;

	psRow = (uiIndex < asRows.NumElements()) ? asRows.InsertAt(uiIndex) : asRows.Add();
	psRow->aszCells.Init();
	psRow->iTime = 0;
	psRow->szNote.Init();
	for (i = 0; i < asColumns.NumElements(); i++)
	{
		psRow->aszCells.Add("");
	}
	return psRow;
}


//////////////////////////////////////////////////////////////////////////
//
// A last row, its cells as the file has them: one for each column, with
// spaces between.  NULL, and no row, if there aren't as many.
//
//////////////////////////////////////////////////////////////////////////
SCircuitTestRow* SCircuitTest::AddRow(const char* szCells, int64 iTime, const char* szNote)
{
	SCircuitTestRow*	psRow;
	CArrayChars			aszCells;
	size				i;

	aszCells.Init();
	aszCells.Split(szCells, ' ');
	psRow = NULL;
	if (aszCells.NumElements() == asColumns.NumElements())
	{
		psRow = InsertRow(asRows.NumElements());
		psRow->iTime = iTime;
		psRow->szNote.Set(szNote);
		for (i = 0; i < aszCells.NumElements(); i++)
		{
			SetCell(asRows.NumElements() - 1, i, aszCells.GetText(i));
		}
	}
	aszCells.Kill();
	return psRow;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void SCircuitTest::RemoveRow(size uiIndex)
{
	asRows.Get(uiIndex)->Kill();
	asRows.RemoveAt(uiIndex);
}


//////////////////////////////////////////////////////////////////////////
//
// Without any spaces: the file has them between a row's cells.
//
//////////////////////////////////////////////////////////////////////////
void SCircuitTest::SetCell(size uiRow, size uiColumn, const char* szCell)
{
	CChars*	pszCell;

	pszCell = asRows.Get(uiRow)->aszCells.Get(uiColumn);
	//noinspection HelperBypassed: compares cells, not paths, which IsSamePath compares as the system does.
	pszCell->Set((StringCompare(szCell, CIRCUIT_TEST_EMPTY_CELL) == 0) ? "" : szCell);
	pszCell->Replace(" ", "");
}


//////////////////////////////////////////////////////////////////////////
//
// NULL if the test says nothing of that part.
//
//////////////////////////////////////////////////////////////////////////
SCircuitTestPart* SCircuitTest::FindPart(const char* szPath)
{
	size	i;

	for (i = 0; i < asParts.NumElements(); i++)
	{
		if (asParts.Get(i)->szPath.Equals(szPath))
		{
			return asParts.Get(i);
		}
	}
	return NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// What of the part is otherwise: a file's path, or a time in nanoseconds;
// empty for the part as it's drawn.  False with why not appended to pszReason,
// and the test as it was, if the text isn't a time it can be.
//
//////////////////////////////////////////////////////////////////////////
bool SCircuitTest::SetPart(const char* szPath, ECircuitTestChange eChange, const char* szText, CChars* pszReason)
{
	SCircuitTestPart*	psPart;
	float64				fTime;
	int64				iTime;
	char*				szEnd;

	fTime = strtod(szText, &szEnd);
	if ((eChange != CTC_Contents) && !StrEmpty(szText) && ((*szEnd != '\0') || !(fTime >= 0) || ((eChange == CTC_DebounceTime) && (fTime == 0))))
	{
		pszReason->AppendList(szText, " isn't a time in nanoseconds", NULL);
		return false;
	}

	psPart = FindPart(szPath);
	if (StrEmpty(szText))
	{
		if (psPart != NULL)
		{
			psPart->Kill();
			asParts.RemoveAt((size)(psPart - asParts.Get(0)));
		}
		return true;
	}
	psPart = (psPart != NULL) ? psPart : AddPart(szPath, "", -1);
	iTime = (eChange != CTC_Contents) ? NanosecondsToTime(fTime) : -1;
	psPart->szContents.Set((eChange == CTC_Contents) ? szText : "");
	psPart->iResetTime = (eChange == CTC_ResetTime) ? iTime : -1;
	psPart->iDebounceTime = (eChange == CTC_DebounceTime) ? iTime : -1;
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// szContents is empty, or a time -1, for a part that has none.
//
//////////////////////////////////////////////////////////////////////////
SCircuitTestPart* SCircuitTest::AddPart(const char* szPath, const char* szContents, int64 iResetTime, int64 iDebounceTime)
{
	SCircuitTestPart*	psPart;

	psPart = asParts.Add();
	psPart->szPath.Init(szPath);
	psPart->szContents.Init(szContents);
	psPart->iResetTime = iResetTime;
	psPart->iDebounceTime = iDebounceTime;
	return psPart;
}


//////////////////////////////////////////////////////////////////////////
//
// Its parts' files' paths from the folder, or in full from it.
//
//////////////////////////////////////////////////////////////////////////
void SCircuitTest::ChangeFilePaths(const char* szDirectory, bool bRelative)
{
	size	i;

	for (i = 0; i < asParts.NumElements(); i++)
	{
		ChangeFilePath(&asParts.Get(i)->szContents, szDirectory, bRelative);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// A <Test> of a <Part> for each, a <Column> for each and a <Row> for each,
// times in nanoseconds.
//
//////////////////////////////////////////////////////////////////////////
void SCircuitTest::SaveXML(CXMLWriter* pcWriter)
{
	SCircuitTestRow*	psRow;
	CChars				szCells;
	size				i;
	size				j;

	pcWriter->Begin("Test");
	pcWriter->Attribute("name", szName.Text());
	pcWriter->Attribute("circuit", szCircuit.Text());
	for (i = 0; i < asParts.NumElements(); i++)
	{
		pcWriter->Begin("Part");
		pcWriter->Attribute("path", asParts.Get(i)->szPath.Text());
		if (!asParts.Get(i)->szContents.Empty())
		{
			pcWriter->Attribute("contents", asParts.Get(i)->szContents.Text());
		}
		if (asParts.Get(i)->iResetTime >= 0)
		{
			pcWriter->Attribute("resetTime", TimeToNanoseconds(asParts.Get(i)->iResetTime));
		}
		if (asParts.Get(i)->iDebounceTime >= 0)
		{
			pcWriter->Attribute("debounceTime", TimeToNanoseconds(asParts.Get(i)->iDebounceTime));
		}
		pcWriter->End();
	}
	for (i = 0; i < asColumns.NumElements(); i++)
	{
		pcWriter->Begin("Column");
		pcWriter->Attribute("pins", asColumns.Get(i)->szPins.Text());
		if (asColumns.Get(i)->fVolts != CIRCUIT_TEST_VOLTS)
		{
			pcWriter->Attribute("volts", asColumns.Get(i)->fVolts);
		}
		pcWriter->End();
	}
	for (i = 0; i < asRows.NumElements(); i++)
	{
		psRow = asRows.Get(i);
		szCells.Init();
		for (j = 0; j < psRow->aszCells.NumElements(); j++)
		{
			szCells.Append((j > 0) ? " " : "");
			szCells.Append(StrEmpty(psRow->aszCells.GetText(j)) ? CIRCUIT_TEST_EMPTY_CELL : psRow->aszCells.GetText(j));
		}
		pcWriter->Begin("Row");
		pcWriter->Attribute("cells", szCells.Text());
		if (psRow->iTime > 0)
		{
			pcWriter->Attribute("time", TimeToNanoseconds(psRow->iTime));
		}
		if (!psRow->szNote.Empty())
		{
			pcWriter->Attribute("note", psRow->szNote.Text());
		}
		pcWriter->End();
		szCells.Kill();
	}
	pcWriter->End();
}


//////////////////////////////////////////////////////////////////////////
//
// Into an uninitialised test, which is empty if it's false.
//
//////////////////////////////////////////////////////////////////////////
bool SCircuitTest::LoadXML(CMarkupTag* pcTag)
{
	STagIterator	sIter;
	CMarkupTag*		pcPart;
	float32			fVolts;
	float64			fTime;
	const char*		szContents;
	float64			fDebounceTime;
	bool			bResult;

	Init("", "");
	bResult = !StrEmpty(pcTag->GetStringAttribute("name")) && !StrEmpty(pcTag->GetStringAttribute("circuit"));
	if (bResult)
	{
		szName.Set(pcTag->GetStringAttribute("name"));
		szCircuit.Set(pcTag->GetStringAttribute("circuit"));
	}
	pcPart = pcTag->GetTag(&sIter);
	while ((pcPart != NULL) && bResult)
	{
		if (pcPart->Is("Column") && !StrEmpty(pcPart->GetStringAttribute("pins")) && (asRows.NumElements() == 0))
		{
			fVolts = CIRCUIT_TEST_VOLTS;
			bResult = (pcPart->GetStringAttribute("volts") == NULL) || (pcPart->GetFloat32Attribute("volts", &fVolts) && (fVolts > 0));
			AddColumn(pcPart->GetStringAttribute("pins"), fVolts);
		}
		else if (pcPart->Is("Part") && !StrEmpty(pcPart->GetStringAttribute("path")))
		{
			szContents = pcPart->GetStringAttribute("contents");
			fTime = -1;
			fDebounceTime = -1;
			bResult = !StrEmpty(szContents) || (pcPart->GetStringAttribute("resetTime") != NULL) || (pcPart->GetStringAttribute("debounceTime") != NULL);
			bResult = bResult && ((pcPart->GetStringAttribute("resetTime") == NULL) || (pcPart->GetFloat64Attribute("resetTime", &fTime) && (fTime >= 0)));
			bResult = bResult && ((pcPart->GetStringAttribute("debounceTime") == NULL) || (pcPart->GetFloat64Attribute("debounceTime", &fDebounceTime) && (fDebounceTime > 0)));
			AddPart(pcPart->GetStringAttribute("path"), (szContents != NULL) ? szContents : "", (fTime >= 0) ? NanosecondsToTime(fTime) : -1, (fDebounceTime >= 0) ? NanosecondsToTime(fDebounceTime) : -1);
		}
		else if (pcPart->Is("Row") && !StrEmpty(pcPart->GetStringAttribute("cells")))
		{
			fTime = 0;
			bResult = (pcPart->GetStringAttribute("time") == NULL) || (pcPart->GetFloat64Attribute("time", &fTime) && (fTime > 0));
			bResult = bResult && (AddRow(pcPart->GetStringAttribute("cells"), NanosecondsToTime(fTime), (pcPart->GetStringAttribute("note") != NULL) ? pcPart->GetStringAttribute("note") : "") != NULL);
		}
		else
		{
			bResult = false;
		}
		pcPart = pcTag->GetNextTag(&sIter);
	}
	if (!bResult)
	{
		gcLogger.Error2(__METHOD__, " A [Test] needs a name, a circuit, a [Column] with pins for each column and then a [Row] for each row, with a cell for each column, and a path and contents, a resetTime or a debounceTime for each [Part]: [", szName.Text(), "].", NULL);
		Kill();
		Init("", "");
	}
	return bResult;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CCircuitTests::Init(void) { masTests.Init(); }


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CCircuitTests::Kill(void)
{
	KillRecords(&masTests);
}


//////////////////////////////////////////////////////////////////////////
//
// A copy of the test, in place of the one of its name if there is one.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitTests::Set(SCircuitTest* psTest)
{
	SCircuitTest*	psOld;
	SCircuitTest	sNew;

	sNew.Init(psTest);
	psOld = FindTest(psTest->szName.Text());
	if (psOld != NULL)
	{
		psOld->Kill();
		*psOld = sNew;
	}
	else
	{
		*masTests.Add() = sNew;
	}
}


//////////////////////////////////////////////////////////////////////////
//
// False if there's no test of the name.
//
//////////////////////////////////////////////////////////////////////////
bool CCircuitTests::Remove(const char* szName)
{
	size	i;

	for (i = 0; i < masTests.NumElements(); i++)
	{
		if (masTests.Get(i)->szName.Equals(szName))
		{
			masTests.Get(i)->Kill();
			masTests.RemoveAt(i);
			return true;
		}
	}
	return false;
}


//////////////////////////////////////////////////////////////////////////
//
// False if there's no test of the name, or there's one of the new name.
//
//////////////////////////////////////////////////////////////////////////
bool CCircuitTests::Rename(const char* szName, const char* szNewName)
{
	if ((FindTest(szName) == NULL) || (FindTest(szNewName) != NULL))
	{
		return false;
	}
	FindTest(szName)->szName.Set(szNewName);
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// The tests of pcSource in place of these.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitTests::Copy(CCircuitTests* pcSource)
{
	size	i;

	Kill();
	Init();
	for (i = 0; i < pcSource->NumTests(); i++)
	{
		masTests.Add()->Init(pcSource->GetTest(i));
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CCircuitTests::RenameCircuit(const char* szCircuit, const char* szNewCircuit)
{
	size	i;

	for (i = 0; i < masTests.NumElements(); i++)
	{
		if (masTests.Get(i)->szCircuit.Equals(szCircuit))
		{
			masTests.Get(i)->szCircuit.Set(szNewCircuit);
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The circuit's tests go to another file's, which replace any of their
// names.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitTests::MoveCircuit(const char* szCircuit, CCircuitTests* pcTo)
{
	size	i;

	for (i = masTests.NumElements(); i > 0; i--)
	{
		if (masTests.Get(i - 1)->szCircuit.Equals(szCircuit))
		{
			pcTo->Set(masTests.Get(i - 1));
			masTests.Get(i - 1)->Kill();
			masTests.RemoveAt(i - 1);
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
size CCircuitTests::NumTests(void) const { return masTests.NumElements(); }
SCircuitTest* CCircuitTests::GetTest(size uiIndex) { return masTests.SafeGet(uiIndex); }


//////////////////////////////////////////////////////////////////////////
//
// NULL if there's no test of the name.
//
//////////////////////////////////////////////////////////////////////////
SCircuitTest* CCircuitTests::FindTest(const char* szName)
{
	size	i;

	for (i = 0; i < masTests.NumElements(); i++)
	{
		if (masTests.Get(i)->szName.Equals(szName))
		{
			return masTests.Get(i);
		}
	}
	return NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// See SCircuitTest::ChangeFilePaths.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitTests::ChangeFilePaths(const char* szDirectory, bool bRelative)
{
	size	i;

	for (i = 0; i < masTests.NumElements(); i++)
	{
		masTests.Get(i)->ChangeFilePaths(szDirectory, bRelative);
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CCircuitTests::SaveXML(CXMLWriter* pcWriter)
{
	size	i;

	for (i = 0; i < masTests.NumElements(); i++)
	{
		masTests.Get(i)->SaveXML(pcWriter);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Adds the test of a <Test> element.
//
//////////////////////////////////////////////////////////////////////////
bool CCircuitTests::LoadXML(CMarkupTag* pcTag)
{
	SCircuitTest	sTest;
	bool			bResult;

	bResult = sTest.LoadXML(pcTag);
	if (bResult && (FindTest(sTest.szName.Text()) != NULL))
	{
		bResult = gcLogger.Error2(__METHOD__, " There are two tests called [", sTest.szName.Text(), "].", NULL);
	}
	if (bResult)
	{
		Set(&sTest);
	}
	sTest.Kill();
	return bResult;
}

