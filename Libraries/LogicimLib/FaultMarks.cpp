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
#include "BaseLib/ArrayRecords.h"
#include "BaseLib/Logger.h"
#include "BaseLib/StringHelper.h"
#include "MicroprocessorLib/StateXMLFields.h"
#include "FaultMarks.h"


static const char*	gaszFaultMarks[FM_Count] = { "", "Recorded", "Not a fault" };


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
const char* GetFaultMarkName(EFaultMark eMark) { return gaszFaultMarks[eMark]; }


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void SFaultMark::Init(EFaultMark eTheMark, const char* szTheFault, const char* szThePart, const char* szTheSymbol, const char* szThePin, const char* szTheText)
{
	eMark = eTheMark;
	szFault.Init(szTheFault);
	szPart.Init(szThePart);
	szSymbol.Init(szTheSymbol);
	szPin.Init(szThePin);
	szText.Init(szTheText);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void SFaultMark::Init(SFaultMark* psSource)
{
	Init(psSource->eMark, psSource->szFault.Text(), psSource->szPart.Text(), psSource->szSymbol.Text(), psSource->szPin.Text(), psSource->szText.Text());
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void SFaultMark::Kill(void)
{
	szText.Kill();
	szPin.Kill();
	szSymbol.Kill();
	szPart.Kill();
	szFault.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
bool SFaultMark::IsSameFault(SFaultMark* psMark)
{
	bool	bSamePart;

	bSamePart = (szSymbol.Empty() || psMark->szSymbol.Empty()) ? szPart.Equals(psMark->szPart) : szSymbol.Equals(psMark->szSymbol);
	return bSamePart && szFault.Equals(psMark->szFault) && szPin.Equals(psMark->szPin);
}


//////////////////////////////////////////////////////////////////////////
//
// "No supply, IC7 pin 14", the fault it marks, appended to pszDest.
//
//////////////////////////////////////////////////////////////////////////
void SFaultMark::AppendPlace(CChars* pszDest)
{
	pszDest->Append(szFault);
	pszDest->Append(", ");
	pszDest->Append(szPart);
	pszDest->Append(" pin ");
	pszDest->Append(szPin);
}


//////////////////////////////////////////////////////////////////////////
//
// "Recorded: 3", appended to pszDest.
//
//////////////////////////////////////////////////////////////////////////
void SFaultMark::AppendMark(CChars* pszDest)
{
	pszDest->Append(gaszFaultMarks[eMark]);
	pszDest->Append(": ");
	pszDest->Append(szText);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CFaultMarks::Init(void) { masMarks.Init(); }


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CFaultMarks::Kill(void)
{
	KillRecords(&masMarks);
}


//////////////////////////////////////////////////////////////////////////
//
// The index of the mark on the fault psMark is on, ARRAY_ELEMENT_NOT_FOUND if
// it has none.
//
//////////////////////////////////////////////////////////////////////////
size CFaultMarks::Find(SFaultMark* psMark)
{
	size	i;

	for (i = 0; i < masMarks.NumElements(); i++)
	{
		if (masMarks.Get(i)->IsSameFault(psMark))
		{
			return i;
		}
	}
	return ARRAY_ELEMENT_NOT_FOUND;
}


//////////////////////////////////////////////////////////////////////////
//
// A copy of the mark, in place of the fault's own if it has one.  FM_None only
// removes that.
//
//////////////////////////////////////////////////////////////////////////
void CFaultMarks::Set(SFaultMark* psMark)
{
	size	uiIndex;

	uiIndex = Find(psMark);
	if (uiIndex != ARRAY_ELEMENT_NOT_FOUND)
	{
		masMarks.Get(uiIndex)->Kill();
		masMarks.RemoveAt(uiIndex, true);
	}
	if (psMark->eMark != FM_None)
	{
		masMarks.Add()->Init(psMark);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The marks of pcSource in place of these.
//
//////////////////////////////////////////////////////////////////////////
void CFaultMarks::Copy(CFaultMarks* pcSource)
{
	size	i;

	Kill();
	Init();
	for (i = 0; i < pcSource->NumMarks(); i++)
	{
		masMarks.Add()->Init(pcSource->GetMark(i));
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
size CFaultMarks::NumMarks(void) const { return masMarks.NumElements(); }
SFaultMark* CFaultMarks::GetMark(size uiIndex) { return masMarks.Get(uiIndex); }


//////////////////////////////////////////////////////////////////////////
//
// A <FaultMark> element for each.
//
//////////////////////////////////////////////////////////////////////////
void CFaultMarks::SaveXML(CXMLWriter* pcWriter)
{
	SFaultMark*	psMark;
	size		i;

	for (i = 0; i < masMarks.NumElements(); i++)
	{
		psMark = masMarks.Get(i);
		pcWriter->Begin("FaultMark");
		pcWriter->Attribute("mark", gaszFaultMarks[psMark->eMark]);
		pcWriter->Attribute("fault", psMark->szFault.Text());
		pcWriter->Attribute("part", psMark->szPart.Text());
		pcWriter->Attribute("symbol", psMark->szSymbol.Text());
		pcWriter->Attribute("pin", psMark->szPin.Text());
		pcWriter->Attribute("text", psMark->szText.Text());
		pcWriter->End();
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Adds the mark of a <FaultMark> element.
//
//////////////////////////////////////////////////////////////////////////
bool CFaultMarks::LoadXML(CMarkupTag* pcTag)
{
	SFaultMark	sMark;
	int			iMark;

	iMark = LoadStateName(pcTag, "mark", gaszFaultMarks, FM_Count);
	if ((iMark <= FM_None) || StrEmpty(pcTag->GetStringAttribute("fault")) || StrEmpty(pcTag->GetStringAttribute("part")) || (pcTag->GetStringAttribute("symbol") == NULL) ||
		StrEmpty(pcTag->GetStringAttribute("pin")) || (pcTag->GetStringAttribute("text") == NULL))
	{
		return gcLogger.Error2(__METHOD__, " A [FaultMark] needs a mark, fault, part, symbol, pin and text.", NULL);
	}
	sMark.Init((EFaultMark)iMark, pcTag->GetStringAttribute("fault"), pcTag->GetStringAttribute("part"), pcTag->GetStringAttribute("symbol"), pcTag->GetStringAttribute("pin"), pcTag->GetStringAttribute("text"));
	Set(&sMark);
	sMark.Kill();
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// Compares two references or pin numbers, "IC7" before "IC10": what's before
// their numbers and then the numbers.
//
//////////////////////////////////////////////////////////////////////////
int CompareNumberedNames(const char* szText1, const char* szText2)
{
	size	i;
	size	uiLength1;
	size	uiLength2;

	for (i = 0; (szText1[i] != '\0') && (szText1[i] == szText2[i]) && ((szText1[i] < '0') || (szText1[i] > '9')); i++)
	{
	}
	uiLength1 = strspn(&szText1[i], "0123456789");
	uiLength2 = strspn(&szText2[i], "0123456789");
	if (uiLength1 != uiLength2)
	{
		return (uiLength1 < uiLength2) ? -1 : 1;
	}
	return StringCompare(&szText1[i], &szText2[i]);
}

