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
#ifndef __FAULT_MARKS_H__
#define __FAULT_MARKS_H__
#include "BaseLib/Chars.h"
#include "BaseLib/ArrayTemplate.h"
#include "BaseLib/XMLWriter.h"
#include "BaseLib/Markup.h"


//What's known of a fault that a check finds in a board, so that it's told of apart from the new ones.
enum EFaultMark
{
	FM_None,
	FM_Recorded,  //It's in a Faults file already.
	FM_NotAFault,
	FM_Count
};


//A mark on the fault of one kind at one pin of a part.  The part is known by the KiCad symbol it's from, as its name may
//change, or by its name if either has none.
struct SFaultMark
{
	EFaultMark	eMark;
	CChars		szFault;  //The kind of fault, by the name it's told with.
	CChars		szPart;
	CChars		szSymbol;
	CChars		szPin;
	CChars		szText;  //Which of the Faults file's it is, or why it isn't a fault.

	void	Init(EFaultMark eMark, const char* szFault, const char* szPart, const char* szSymbol, const char* szPin, const char* szText);
	void	Init(SFaultMark* psSource);
	void	Kill(void);

	bool	IsSameFault(SFaultMark* psMark);
	void	AppendPlace(CChars* pszDest);
	void	AppendMark(CChars* pszDest);
};


//The marks of a board's file (see SProjectFile), at most one for each fault.  They're of the board and not of its
//circuits: it can be converted again and keep them, and marking a fault doesn't count as editing it.
class CFaultMarks
{
protected:
	CArrayTemplate<SFaultMark>	masMarks;

public:
	void		Init(void);
	void		Kill(void);

	void		Set(SFaultMark* psMark);
	void		Copy(CFaultMarks* pcSource);
	size		NumMarks(void) const;
	SFaultMark*	GetMark(size uiIndex);

	void		SaveXML(CXMLWriter* pcWriter);
	bool		LoadXML(CMarkupTag* pcTag);

protected:
	size		Find(SFaultMark* psMark);
};


const char*	GetFaultMarkName(EFaultMark eMark);
int			CompareNumberedNames(const char* szText1, const char* szText2);


#endif // __FAULT_MARKS_H__

