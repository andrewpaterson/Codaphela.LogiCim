/** ---------------- COPYRIGHT NOTICE, DISCLAIMER, and LICENSE ------------- **

Copyright (c) 2026 Andrew Paterson

This file is part of The Codaphela Project: Codaphela LogiCim

Codaphela LogiCim is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Codaphela LogiCim is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Codaphela LogiCim.  If not, see <http://www.gnu.org/licenses/>.

** ------------------------------------------------------------------------ **/
#ifndef __LOGICIM_APP_H__
#define __LOGICIM_APP_H__
#include "StandardLib/Object.h"
#include "StandardLib/Pointer.h"
#include "InputLib/Input.h"
#include "InputLib/NativeInput.h"
#include "WindowLib/Window.h"
#include "WindowLib/WindowInputSource.h"
#include "WindowLib/ComponentInput.h"
#include "WindowLib/NativeWindowFactory.h"
#include "LogicimWindowData.h"
#include "LogicimWindowContent.h"


//LogiCim: its window, the window's content and the input that drives it.  RunLogicimApp makes it, adds it to the root,
//runs it and removes it from the root.
//Design page: Libraries/LogicimLib/Docs/logicim/app.md
class CLogicimApp : public CObject
{
CONSTRUCTABLE(CLogicimApp);
DESTRUCTABLE(CLogicimApp);
protected:
	SLogicimWindowData			msData;
	Ptr<CWindow>				mpWindow;
	Ptr<CLogicimWindowContent>	mpContent;
	Ptr<CInput>					mpInput;
	Ptr<CWindowInputSource>		mpInputSource;
	CComponentInput				mcComponentInput;
	bool						mbValid;
	bool						mbInputs;  //The component input is initialised.

public:
	void	Init(void);
	bool	Setup(CNativeWindowFactory* pcNativeFactory, CNativeInput* pcNativeInput, const char* szInputDirectory);
	void	Class(void) override;
	void	Free(void) override;

	bool	Run(void);
	bool	Check(const char* szSteps);

protected:
	bool	CheckStep(const char* szStep);
	void	PrintCommands(void);
	void	PrintKeysCommand(const char* szStep);
	void	PrintPlace(void);
	void	PrintHistory(void);
	void	PrintTabs(void);
	void	GoToStep(const char* szStep, bool bPick);
	void	NewTab(const char* szStep);
	void	ReadPlaceStep(const char* szStep, SCircuitPlace* psDest);
	bool	SelectTreeNode(Ptr<CTreeContainer> pTree, const char* szNode);
	void	RenameStep(const char* szStep);
	void	NewSubcircuitStep(const char* szStep);
	void	AddFileStep(const char* szStep);
	void	CheckFolderStep(const char* szStep);
	void	CanvasMenuStep(const char* szStep);
	bool	TestStep(const char* szStep);
	void	TestCellStep(Ptr<CTable> pTable, const char* szStep);
	void	TestColumnStep(const char* szStep);
	void	TestFolderStep(const char* szStep);
	void	PrintTests(void);
	void	MarkFaultStep(const char* szStep);
	void	MoveToFileStep(const char* szStep);
	void	RemoveFileStep(const char* szStep);
	void	PrintRenameTarget(const char* szStep);
	void	PrintTree(const char* szName, Ptr<CTreeContainer> pTree);
	void	ShowPlace(const char* szStep);
	void	PrintMenus(void);
	void	PrintRecent(void);
	void	PrintPanes(void);
	void	CountButtons(Ptr<CComponent> pComponent, size* puiWithCommand, size* puiWithout);
};


//What every platform's main does around its native window factory and input.
void	InitLogicimGlobals(void);
void	KillLogicimGlobals(void);
bool	RunLogicimApp(CNativeWindowFactory* pcNativeFactory, CNativeInput* pcNativeInput, const char* szInputDirectory);


#endif // __LOGICIM_APP_H__

