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
#include <math.h>
#include "BaseLib/ConstructorCall.h"
#include "BaseLib/Logger.h"
#include "BaseLib/PointerFunctions.h"
#include "BaseLib/StringHelper.h"
#include "MicroprocessorLib/CircuitSimulation.h"
#include "MicroprocessorLib/SubcircuitInstance.h"
#include "MicroprocessorLib/SubcircuitSimulation.h"
#include "CircuitView.h"
#include "CircuitViews.h"
#include "SubcircuitInstanceView.h"


//A side of an instance's pins grouped by anchour, as Logicim's PinViewLists: each group sorted by weight and then
//name (and then the order the pins are in their circuit), the centre group spread out from the middle and the
//positive group reversed.  The pin size is the pins and a space between groups; the extended size has a space at
//each end too.  A side with fixed positions (see CCircuitView::SetPinPositions) has all its pins in the negative
//group, each at its weight's position, and its pin size is all its positions.
struct SPinSide
{
	CArrayTemplatePtr<CPinView>		apcNegative;
	CArrayTemplatePtr<CPinView>		apcCentre;
	CArrayTemplatePtr<CPinView>		apcPositive;
	int								iPositions;  //The side's fixed pin positions, 0 if its pins are in order.
	int								iPinSize;
	int								iExtendedSize;

	void	Init(CCircuitView* pcCircuit, EPinAlignment eAlignment, int iSpacing);
	void	Kill(void);
};


//Where a pin is along its side, as Logicim's PinViewOffset.
struct SPinOffset
{
	CPinView*	pcPin;
	int			iOffset;
};


typedef CArrayTemplate<SPinOffset>	CArrayPinOffset;


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
static int IntMin(int i1, int i2)
{
	return (i1 < i2) ? i1 : i2;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
static int IntMax(int i1, int i2)
{
	return (i1 > i2) ? i1 : i2;
}


//////////////////////////////////////////////////////////////////////////
//
// Weight, then name.
//
//////////////////////////////////////////////////////////////////////////
static int ComparePinViews(CPinView* pcPin1, CPinView* pcPin2)
{
	if (pcPin1->GetWeight() != pcPin2->GetWeight())
	{
		return (pcPin1->GetWeight() < pcPin2->GetWeight()) ? -1 : 1;
	}
	return StringCompare(pcPin1->GetName(), pcPin2->GetName());
}


//////////////////////////////////////////////////////////////////////////
//
// A stable insertion sort, so pins that compare equal stay in the order
// they're in their circuit (as Logicim's ids).
//
//////////////////////////////////////////////////////////////////////////
static void SortPinViews(CArrayTemplatePtr<CPinView>* papcPins)
{
	size		i;
	size		j;
	CPinView*	pcPin;

	for (i = 1; i < papcPins->NumElements(); i++)
	{
		pcPin = papcPins->GetPtr(i);
		j = i;
		while ((j > 0) && (ComparePinViews(papcPins->GetPtr(j - 1), pcPin) > 0))
		{
			papcPins->SetPtr(j, papcPins->GetPtr(j - 1));
			j--;
		}
		papcPins->SetPtr(j, pcPin);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Logicim's orderCenterPins: the first pin in the middle and the rest
// alternately before and after it.
//
//////////////////////////////////////////////////////////////////////////
static void OrderCentrePinViews(CArrayTemplatePtr<CPinView>* papcPins)
{
	CArrayTemplatePtr<CPinView>	apcOrdered;
	int							iEven;
	int							iOdd;
	bool						bEven;
	size						i;
	int							iIndex;

	if (papcPins->NumElements() == 0)
	{
		return;
	}

	apcOrdered.Init();
	for (i = 0; i < papcPins->NumElements(); i++)
	{
		apcOrdered.Add(NULL);
	}
	iEven = ((int)papcPins->NumElements() - 1) / 2;
	iOdd = iEven + 1;
	bEven = true;
	for (i = 0; i < papcPins->NumElements(); i++)
	{
		if (bEven)
		{
			iIndex = iEven;
			iEven--;
		}
		else
		{
			iIndex = iOdd;
			iOdd++;
		}
		apcOrdered.SetPtr(iIndex, papcPins->GetPtr(i));
		bEven = !bEven;
	}
	for (i = 0; i < papcPins->NumElements(); i++)
	{
		papcPins->SetPtr(i, apcOrdered.GetPtr(i));
	}
	apcOrdered.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
static void ReversePinViews(CArrayTemplatePtr<CPinView>* papcPins)
{
	size		i;
	size		uiNum;
	CPinView*	pcPin;

	uiNum = papcPins->NumElements();
	for (i = 0; i < uiNum / 2; i++)
	{
		pcPin = papcPins->GetPtr(i);
		papcPins->SetPtr(i, papcPins->GetPtr(uiNum - 1 - i));
		papcPins->SetPtr(uiNum - 1 - i, pcPin);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The circuit's pins on the side, as Logicim's QuadPinViewLists, iSpacing
// grid units apart.  Its pin size is how far its pins and the gaps
// between their groups reach along the side, and its extended size that
// and a pin's room at each end, plus one.
//
//////////////////////////////////////////////////////////////////////////
void SPinSide::Init(CCircuitView* pcCircuit, EPinAlignment eAlignment, int iSpacing)
{
	CArrayTemplatePtr<CPinView>	apcPins;
	size						i;
	CPinView*					pcPin;
	int							iGroups;

	apcNegative.Init();
	apcCentre.Init();
	apcPositive.Init();
	iPositions = pcCircuit->GetPinPositions(eAlignment);

	apcPins.Init();
	GetCircuitPinViews(pcCircuit, &apcPins);
	for (i = 0; i < apcPins.NumElements(); i++)
	{
		pcPin = apcPins.GetPtr(i);
		if (pcPin->GetAlignment() == eAlignment)
		{
			if ((iPositions > 0) || (pcPin->GetAnchour() == PAN_Negative))
			{
				apcNegative.Add(pcPin);
			}
			else if (pcPin->GetAnchour() == PAN_Centre)
			{
				apcCentre.Add(pcPin);
			}
			else if (pcPin->GetAnchour() == PAN_Positive)
			{
				apcPositive.Add(pcPin);
			}
		}
	}
	apcPins.Kill();

	SortPinViews(&apcNegative);
	SortPinViews(&apcCentre);
	SortPinViews(&apcPositive);
	OrderCentrePinViews(&apcCentre);
	ReversePinViews(&apcPositive);

	if (iPositions > 0)
	{
		iPinSize = iSpacing * iPositions;
		iExtendedSize = iPinSize + iSpacing + 1;
		return;
	}

	iGroups = 0;
	iGroups += (apcNegative.NumElements() > 0) ? 1 : 0;
	iGroups += (apcCentre.NumElements() > 0) ? 1 : 0;
	iGroups += (apcPositive.NumElements() > 0) ? 1 : 0;
	if (iGroups == 0)
	{
		iPinSize = 0;
		iExtendedSize = 0;
	}
	else
	{
		iPinSize = iSpacing * ((iGroups - 1) + (int)(apcNegative.NumElements() + apcCentre.NumElements() + apcPositive.NumElements()));
		iExtendedSize = iPinSize + iSpacing + 1;
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void SPinSide::Kill(void)
{
	apcPositive.Kill();
	apcCentre.Kill();
	apcNegative.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Offsets iSpacing apart from iOffset, and a space after them; the offset
// after that space.
//
//////////////////////////////////////////////////////////////////////////
static int AddPinOffsets(CArrayPinOffset* pasOffsets, int iOffset, int iSpacing, CArrayTemplatePtr<CPinView>* papcPins)
{
	size			i;
	SPinOffset*		psOffset;

	if (papcPins->NumElements() > 0)
	{
		for (i = 0; i < papcPins->NumElements(); i++)
		{
			psOffset = pasOffsets->Add();
			psOffset->pcPin = papcPins->GetPtr(i);
			psOffset->iOffset = iOffset;
			iOffset += iSpacing;
		}
		iOffset += iSpacing;
	}
	return iOffset;
}


//////////////////////////////////////////////////////////////////////////
//
// Logicim's calculatePinViewOffsets: the negative pins from just after
// iOffset, the positive pins up to iOpposite and the centre pins in the
// middle of the space left (on the pins' spacing), into an initialised
// array.
//
//////////////////////////////////////////////////////////////////////////
static void CalculatePinOffsets(CArrayPinOffset* pasOffsets, SPinSide* psSide, int iOffset, int iOpposite, int iSpacing)
{
	int				iMissing;
	int				iLastNegative;
	size			i;
	SPinOffset*		psOffset;
	int				iPosition;

	//Fixed positions: each pin at its weight's, as the negative pins are when there's one at every position.
	if (psSide->iPositions > 0)
	{
		for (i = 0; i < psSide->apcNegative.NumElements(); i++)
		{
			iPosition = psSide->apcNegative.GetPtr(i)->GetWeight();
			iPosition = (iPosition < 0) ? 0 : ((iPosition >= psSide->iPositions) ? psSide->iPositions - 1 : iPosition);
			psOffset = pasOffsets->Add();
			psOffset->pcPin = psSide->apcNegative.GetPtr(i);
			psOffset->iOffset = iOffset + iSpacing * (iPosition + 1);
		}
		return;
	}

	iMissing = (iOpposite - iOffset) - psSide->iPinSize;
	iLastNegative = AddPinOffsets(pasOffsets, iOffset + iSpacing, iSpacing, &psSide->apcNegative);
	AddPinOffsets(pasOffsets, iOpposite - iSpacing * (int)psSide->apcPositive.NumElements(), iSpacing, &psSide->apcPositive);
	AddPinOffsets(pasOffsets, iLastNegative + (iMissing / (2 * iSpacing)) * iSpacing, iSpacing, &psSide->apcCentre);
}


//////////////////////////////////////////////////////////////////////////
//
// Logicim's PinViewOffsets.calculateMaxSize: the larger of two extended
// sizes, less one.
//
//////////////////////////////////////////////////////////////////////////
static int CalculateMaxGridSize(int iFirst, int iSecond)
{
	iFirst = (iFirst != 0) ? iFirst - 1 : 0;
	iSecond = (iSecond != 0) ? iSecond - 1 : 0;
	return IntMax(iFirst, iSecond);
}


//////////////////////////////////////////////////////////////////////////
//
// The widest of the side's pins' labels, measured as the pins' own bold
// labels (as Logicim does).
//
//////////////////////////////////////////////////////////////////////////
static float64 MaxPinLabelWidth(CCircuitFonts* pcFonts, SPinSide* psSide)
{
	CArrayTemplatePtr<CPinView>*	apapcGroups[3];
	size							i;
	size							j;
	float64							fWidth;
	float64							fMax;

	apapcGroups[0] = &psSide->apcNegative;
	apapcGroups[1] = &psSide->apcCentre;
	apapcGroups[2] = &psSide->apcPositive;
	fMax = 0;
	for (i = 0; i < 3; i++)
	{
		for (j = 0; j < apapcGroups[i]->NumElements(); j++)
		{
			fWidth = pcFonts->Measure(CF_SansSerifBold, VALUE_FONT_SIZE, apapcGroups[i]->GetPtr(j)->GetName()).fWidth;
			if (fWidth > fMax)
			{
				fMax = fWidth;
			}
		}
	}
	return fMax;
}


//////////////////////////////////////////////////////////////////////////
//
// Logicim's TopBottomPinViewOffsets: the span of the left and right sides
// widened (evenly) to fit their pins.
//
//////////////////////////////////////////////////////////////////////////
static void FitLeftRightPins(SPinSide* psLeft, SPinSide* psRight, int* piTop, int* piBottom)
{
	int		iMaxGridHeight;
	int		iSize;
	int		iHeight;

	iMaxGridHeight = CalculateMaxGridSize(psLeft->iExtendedSize, psRight->iExtendedSize);
	iSize = *piBottom - *piTop;
	if (iMaxGridHeight >= iSize)
	{
		iHeight = iMaxGridHeight - iSize;
		*piTop -= iHeight / 2;
		*piBottom += iHeight - (iHeight / 2);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Logicim's SubcircuitView.findAllPins: the circuit's pins in the order
// they're in it.
//
//////////////////////////////////////////////////////////////////////////
void GetCircuitPinViews(CCircuitView* pcCircuit, CArrayTemplatePtr<CPinView>* papcPins)
{
	size				i;
	CComponentView*		pcComponent;

	for (i = 0; i < pcCircuit->NumComponents(); i++)
	{
		pcComponent = pcCircuit->GetComponent(i);
		if (StringCompare(pcComponent->GetType(), "Pin") == 0)
		{
			papcPins->Add((CPinView*)pcComponent);
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// A new instance, laid out with the fonts, its pins iPinSpacing grid
// units apart.
//
//////////////////////////////////////////////////////////////////////////
void CSubcircuitInstanceView::Init(int32 x, int32 y, ERotation eRotation, const char* szName, const char* szComment, CCircuitView* pcInstanceCircuitView, CCircuitFonts* pcFonts, int32 iPinSpacing)
{
	SSubcircuitInstanceLayout	sLayout;

	MeasureLayout(pcFonts, pcInstanceCircuitView, szName, szComment, iPinSpacing, &sLayout);
	Init(x, y, eRotation, szName, szComment, pcInstanceCircuitView->GetTypeName(), &sLayout);
	SetInstanceCircuitView(pcInstanceCircuitView);
}


//////////////////////////////////////////////////////////////////////////
//
// Its subcircuit is pcCopy from now on, a copy of the one it has, so its
// box and pins stay.  Not while it's simulated.
//
//////////////////////////////////////////////////////////////////////////
void CSubcircuitInstanceView::ChangeToCopy(CCircuitView* pcCopy)
{
	mpcInstanceCircuitView = pcCopy;
}


//////////////////////////////////////////////////////////////////////////
//
// An instance of the subcircuit named szTypeName, which has no pins or
// shapes until the subcircuit is set.
//
//////////////////////////////////////////////////////////////////////////
void CSubcircuitInstanceView::Init(int32 x, int32 y, ERotation eRotation, const char* szName, const char* szComment, const char* szTypeName, SSubcircuitInstanceLayout* psLayout)
{
	CComponentView::Init(x, y, eRotation, szName);
	mszTypeName.Init(szTypeName);
	mszComment.Init(szComment);
	mszFile.Init();
	mpcInstanceCircuitView = NULL;
	mpcKeptPins = NULL;
	mbNameFollowed = false;
	msLayout = *psLayout;
	masPins.Init();
	mszPinsKey.Init();
	muiTypeText = 0;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CSubcircuitInstanceView::Kill(void)
{
	mszPinsKey.Kill();
	masPins.Kill();
	SafeKill(mpcKeptPins);
	mpcInstanceCircuitView = NULL;
	mszFile.Kill();
	mszComment.Kill();
	mszTypeName.Kill();
	CComponentView::Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Sets the subcircuit, which must have the instance's type name unless
// it's in another file (the instance then takes its name), and lays out
// its pins: as they were saved if they've changed since (see
// IsOutOfDate).  It can only be set once.
//
//////////////////////////////////////////////////////////////////////////
bool CSubcircuitInstanceView::SetInstanceCircuitView(CCircuitView* pcInstanceCircuitView)
{
	if (mpcInstanceCircuitView != NULL)
	{
		return gcLogger.Error2(__METHOD__, " Instance [", mszName.Text(), "] already has its subcircuit.", NULL);
	}
	if (!mszFile.Empty())
	{
		mbNameFollowed = !mszTypeName.Equals(pcInstanceCircuitView->GetTypeName());
		mszTypeName.Set(pcInstanceCircuitView->GetTypeName());
	}
	else if (!mszTypeName.Equals(pcInstanceCircuitView->GetTypeName()))
	{
		return gcLogger.Error2(__METHOD__, " Instance [", mszName.Text(), "] is of [", mszTypeName.Text(), "], not [", pcInstanceCircuitView->GetTypeName(), "].", NULL);
	}
	mpcInstanceCircuitView = pcInstanceCircuitView;
	if (KeptPinsDiffer())
	{
		LayOut(mpcKeptPins);
	}
	else
	{
		SafeKill(mpcKeptPins);
		LayOut(mpcInstanceCircuitView);
	}
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// Whether the pins it was saved with aren't what its subcircuit has now.
//
//////////////////////////////////////////////////////////////////////////
bool CSubcircuitInstanceView::KeptPinsDiffer(void)
{
	CChars	szKept;
	CChars	szNow;
	bool	bDiffer;

	if (mpcKeptPins == NULL)
	{
		return false;
	}
	szKept.Init();
	szNow.Init();
	GetPinsKey(mpcKeptPins, false, &szKept);
	GetPinsKey(mpcInstanceCircuitView, false, &szNow);
	bDiffer = !szKept.Equals(szNow.Text());
	szNow.Kill();
	szKept.Kill();
	return bDiffer;
}


//////////////////////////////////////////////////////////////////////////
//
// Whether its subcircuit has changed so that it must be laid out again
// (UpdatePins): its pins, or its name since a file it's in was saved.
//
//////////////////////////////////////////////////////////////////////////
bool CSubcircuitInstanceView::IsOutOfDate(void)
{
	return mbNameFollowed || PinsChanged();
}


//////////////////////////////////////////////////////////////////////////
//
// The file its subcircuit is the main circuit of, empty for a subcircuit
// in the file that the instance is in.  Set before its subcircuit is.
//
//////////////////////////////////////////////////////////////////////////
void CSubcircuitInstanceView::SetFile(const char* szFile)
{
	mszFile.Set(szFile);
}


const char* CSubcircuitInstanceView::GetFile(void) const { return mszFile.Text(); }
CCircuitView* CSubcircuitInstanceView::GetKeptPins(void) const { return mpcKeptPins; }


//////////////////////////////////////////////////////////////////////////
//
// The file's path, as a memory's contents'.
//
//////////////////////////////////////////////////////////////////////////
void CSubcircuitInstanceView::ChangeFilePaths(const char* szDirectory, bool bRelative)
{
	ChangeFilePath(&mszFile, szDirectory, bRelative);
}


//The box of a subcircuit instance in Logicim's frame, R (see CSubcircuitInstanceView::MeasureLayout).
struct SSubcircuitBoxR
{
	int		iLeft;
	int		iTop;
	int		iRight;
	int		iBottom;
};


//////////////////////////////////////////////////////////////////////////
//
// Stacks the texts shown down the instance, as Logicim's
// TextView.centerHorizontally: each text's X in R (0 for those not shown).
//
//////////////////////////////////////////////////////////////////////////
static void StackSubcircuitTexts(SCircuitTextSize* asSizes, bool* abShown, float64** apfX)
{
	float64		fHeight;
	float64		fMaxOffset;
	float64		fOffset;
	size		i;

	fHeight = 0;
	fMaxOffset = 0;
	for (i = 0; i < 3; i++)
	{
		*apfX[i] = 0;
		if (abShown[i])
		{
			fHeight += asSizes[i].fHeight;
			if (asSizes[i].fHeight / 2 > fMaxOffset)
			{
				fMaxOffset = asSizes[i].fHeight / 2;
			}
		}
	}
	fOffset = -fHeight / 2 + fMaxOffset;
	for (i = 0; i < 3; i++)
	{
		if (abShown[i])
		{
			*apfX[i] = fOffset;
			fOffset += asSizes[i].fHeight;
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The padded box around the texts shown, in R (TextView.calculateTopLeft
// and calculateBottomRight, turned right into R).
//
//////////////////////////////////////////////////////////////////////////
static void GetSubcircuitTextBox(SCircuitTextSize* asSizes, bool* abShown, float64** apfX, SSubcircuitBoxR* psBox)
{
	float64		fMinX;
	float64		fMaxX;
	float64		fMaxY;
	size		i;
	bool		bFirst;

	bFirst = true;
	fMinX = 0;
	fMaxX = 0;
	fMaxY = 0;
	for (i = 0; i < 3; i++)
	{
		if (abShown[i])
		{
			if (bFirst || (*apfX[i] - asSizes[i].fHeight / 2 < fMinX))
			{
				fMinX = *apfX[i] - asSizes[i].fHeight / 2;
			}
			if (bFirst || (*apfX[i] + asSizes[i].fHeight / 2 > fMaxX))
			{
				fMaxX = *apfX[i] + asSizes[i].fHeight / 2;
			}
			if (bFirst || (asSizes[i].fWidth / 2 + asSizes[i].fHeight / 4 > fMaxY))
			{
				fMaxY = asSizes[i].fWidth / 2 + asSizes[i].fHeight / 4;
			}
			bFirst = false;
		}
	}
	psBox->iLeft = -(int)ceil(fMaxY + 0.4);
	psBox->iRight = -(int)floor(-fMaxY - 0.4);
	psBox->iTop = (int)floor(fMinX);
	psBox->iBottom = (int)ceil(fMaxX);
}


//////////////////////////////////////////////////////////////////////////
//
// Widens each side of the box in R to fit its pins, iPinSpacing apart,
// and their labels (Logicim's LeftRightPinViewOffsets and
// TopBottomPinViewOffsets).
//
//////////////////////////////////////////////////////////////////////////
static void FitSubcircuitPins(CCircuitFonts* pcFonts, CCircuitView* pcInstanceCircuitView, int32 iPinSpacing, SSubcircuitBoxR* psBox)
{
	SPinSide	sTop;
	SPinSide	sBottom;
	SPinSide	sLeft;
	SPinSide	sRight;
	int			iMaxGridWidth;
	int			iTop;
	int			iBottom;

	sTop.Init(pcInstanceCircuitView, PA_Top, iPinSpacing);
	sBottom.Init(pcInstanceCircuitView, PA_Bottom, iPinSpacing);
	sLeft.Init(pcInstanceCircuitView, PA_Left, iPinSpacing);
	sRight.Init(pcInstanceCircuitView, PA_Right, iPinSpacing);

	//LeftRightPinViewOffsets.
	iMaxGridWidth = CalculateMaxGridSize(sTop.iExtendedSize, sBottom.iExtendedSize);
	psBox->iTop = IntMin(psBox->iTop, (int)ceil(psBox->iTop - MaxPinLabelWidth(pcFonts, &sTop)));
	psBox->iBottom = IntMax(psBox->iBottom, (int)floor(psBox->iBottom + MaxPinLabelWidth(pcFonts, &sBottom)));
	psBox->iLeft = IntMin(psBox->iLeft, -(iMaxGridWidth / 2));
	psBox->iRight = IntMax(psBox->iRight, iMaxGridWidth - iMaxGridWidth / 2);

	//TopBottomPinViewOffsets.
	iTop = psBox->iTop;
	iBottom = psBox->iBottom;
	FitLeftRightPins(&sLeft, &sRight, &iTop, &iBottom);
	psBox->iTop = IntMin(psBox->iTop, iTop);
	psBox->iBottom = IntMax(psBox->iBottom, iBottom);

	//The left side's pins go on R's right and the right side's on R's left.
	psBox->iRight = IntMax(psBox->iRight, (int)ceil(psBox->iRight + MaxPinLabelWidth(pcFonts, &sLeft)));
	psBox->iLeft = IntMin(psBox->iLeft, (int)floor(psBox->iLeft - MaxPinLabelWidth(pcFonts, &sRight)));

	sRight.Kill();
	sLeft.Kill();
	sBottom.Kill();
	sTop.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// As Logicim's createTypeGraphics and createPinsAndGraphics.  Logicim
// works in a frame turned against the instance's; it's kept here, as R,
// so the steps read as Logicim's, and turned into the instance's at the
// end (R's x is -x and R's y is y).  The type name, comment and name are
// stacked down the instance, each centred, and their box is padded; then
// each side is widened to fit its pins and their labels.
//
//////////////////////////////////////////////////////////////////////////
void CSubcircuitInstanceView::MeasureLayout(CCircuitFonts* pcFonts, CCircuitView* pcInstanceCircuitView, const char* szName, const char* szComment, int32 iPinSpacing, SSubcircuitInstanceLayout* psLayout)
{
	SCircuitTextSize	asSizes[3];
	bool				abShown[3];
	float64*			apfX[3];
	SSubcircuitBoxR		sBox;

	asSizes[0] = pcFonts->Measure(CF_SansSerifBold, SUBCIRCUIT_TYPE_FONT_SIZE, pcInstanceCircuitView->GetTypeName());
	abShown[0] = true;
	asSizes[1] = pcFonts->Measure(CF_SansSerif, SUBCIRCUIT_TEXT_FONT_SIZE, szComment);
	abShown[1] = !StrEmpty(szComment);
	asSizes[2] = pcFonts->Measure(CF_SansSerif, SUBCIRCUIT_TEXT_FONT_SIZE, szName);
	abShown[2] = !StrEmpty(szName);
	apfX[0] = &psLayout->fTypeY;
	apfX[1] = &psLayout->fCommentY;
	apfX[2] = &psLayout->fNameY;

	StackSubcircuitTexts(asSizes, abShown, apfX);
	GetSubcircuitTextBox(asSizes, abShown, apfX, &sBox);
	psLayout->iPinSpacing = (iPinSpacing >= 1) ? iPinSpacing : 1;
	FitSubcircuitPins(pcFonts, pcInstanceCircuitView, psLayout->iPinSpacing, &sBox);

	psLayout->sBox.Init(SInt32Vec2(-sBox.iRight, sBox.iTop), SInt32Vec2(-sBox.iLeft, sBox.iBottom));
}


//////////////////////////////////////////////////////////////////////////
//
// The shapes and port views from the kept layout and pcPins' pins, the
// subcircuit's or those the instance was saved with.  The pins' offsets along their sides only depend on how many there
// are and the box, so they come out where Logicim put them when it was
// measured.
//
//////////////////////////////////////////////////////////////////////////
void CSubcircuitInstanceView::LayOut(CCircuitView* pcPins)
{
	SPinSide			sTop;
	SPinSide			sBottom;
	SPinSide			sLeft;
	SPinSide			sRight;
	int					iMaxGridWidth;
	int					iLeftR;
	int					iTopR;
	int					iRightR;
	int					iBottomR;
	int					iTop;
	int					iBottom;
	size				uiShape;

	iLeftR = -msLayout.sBox.sMaximum.x;
	iRightR = -msLayout.sBox.sMinimum.x;
	iTopR = msLayout.sBox.sMinimum.y;
	iBottomR = msLayout.sBox.sMaximum.y;

	mcShapes.AddRectangle(msLayout.sBox.sMinimum.x, msLayout.sBox.sMinimum.y, msLayout.sBox.sMaximum.x, msLayout.sBox.sMaximum.y, true, true);

	sTop.Init(pcPins, PA_Top, msLayout.iPinSpacing);
	sBottom.Init(pcPins, PA_Bottom, msLayout.iPinSpacing);
	sLeft.Init(pcPins, PA_Left, msLayout.iPinSpacing);
	sRight.Init(pcPins, PA_Right, msLayout.iPinSpacing);

	iMaxGridWidth = CalculateMaxGridSize(sTop.iExtendedSize, sBottom.iExtendedSize);
	AddSidePins(&sTop, -(iMaxGridWidth / 2), iMaxGridWidth - iMaxGridWidth / 2, msLayout.iPinSpacing, iTopR, 0, -1, TA_Left, 1);
	AddSidePins(&sBottom, -(iMaxGridWidth / 2), iMaxGridWidth - iMaxGridWidth / 2, msLayout.iPinSpacing, iBottomR, 0, 1, TA_Right, 1);

	iTop = iTopR;
	iBottom = iBottomR;
	FitLeftRightPins(&sLeft, &sRight, &iTop, &iBottom);
	AddSidePins(&sLeft, iTop, iBottom, msLayout.iPinSpacing, -iRightR, -1, 0, TA_Left, 0);
	AddSidePins(&sRight, iTop, iBottom, msLayout.iPinSpacing, -iLeftR, 1, 0, TA_Right, 0);

	sRight.Kill();
	sLeft.Kill();
	sBottom.Kill();
	sTop.Kill();

	muiTypeText = mcShapes.NumShapes();
	mcShapes.AddText(0, msLayout.fTypeY, mszTypeName.Text(), CF_SansSerifBold, SUBCIRCUIT_TYPE_FONT_SIZE, TA_Centre);
	if (!mszComment.Empty())
	{
		uiShape = mcShapes.NumShapes();
		mcShapes.AddText(0, msLayout.fCommentY, mszComment.Text(), CF_SansSerif, SUBCIRCUIT_TEXT_FONT_SIZE, TA_Centre);
		mcShapes.SetBorder(uiShape, SC_CommentText);
	}
	if (!mszName.Empty())
	{
		mcShapes.AddText(0, msLayout.fNameY, mszName.Text(), CF_SansSerif, SUBCIRCUIT_TEXT_FONT_SIZE, TA_Centre);
	}
	CalculateBounds();

	mszPinsKey.Kill();
	mszPinsKey.Init();
	GetPinsKey(pcPins, true, &mszPinsKey);
}


//////////////////////////////////////////////////////////////////////////
//
// Appends what the layout is made from to psz: pcPins' fixed pin
// positions and, for each of its pins in order, the pin itself (with
// bPins) and what of it the layout reads.  Read from the circuit as it is
// now, never from masPins, whose pins may have been freed.
//
//////////////////////////////////////////////////////////////////////////
void CSubcircuitInstanceView::GetPinsKey(CCircuitView* pcPins, bool bPins, CChars* psz)
{
	CArrayTemplatePtr<CPinView>	apcPins;
	size						i;
	CPinView*					pcPin;

	psz->Append(pcPins->GetPinPositions(PA_Left));
	psz->Append(',');
	psz->Append(pcPins->GetPinPositions(PA_Right));
	psz->Append(',');
	psz->Append(pcPins->GetPinPositions(PA_Top));
	psz->Append(',');
	psz->Append(pcPins->GetPinPositions(PA_Bottom));

	apcPins.Init();
	GetCircuitPinViews(pcPins, &apcPins);
	for (i = 0; i < apcPins.NumElements(); i++)
	{
		pcPin = apcPins.GetPtr(i);
		psz->Append(';');
		if (bPins)
		{
			psz->Append((size)pcPin);
		}
		psz->Append(',');
		psz->Append(pcPin->GetName());
		psz->Append(',');
		psz->Append(pcPin->GetBitWidth());
		psz->Append(',');
		psz->Append(pcPin->GetWeight());
		psz->Append(',');
		psz->Append((int)pcPin->GetAlignment());
		psz->Append(',');
		psz->Append((int)pcPin->GetAnchour());
		psz->Append(',');
		psz->Append(pcPin->IsInverting() ? '1' : '0');
		psz->Append(pcPin->IsClockNotch() ? '1' : '0');
	}
	apcPins.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Whether the subcircuit's pins have changed since the instance was laid
// out: one added, taken out or changed.
//
//////////////////////////////////////////////////////////////////////////
bool CSubcircuitInstanceView::PinsChanged(void)
{
	CChars	sz;
	bool	bChanged;

	if (mpcInstanceCircuitView == NULL)
	{
		return false;
	}
	sz.Init();
	GetPinsKey(mpcInstanceCircuitView, true, &sz);
	bChanged = !sz.Equals(mszPinsKey);
	sz.Kill();
	return bChanged;
}


//////////////////////////////////////////////////////////////////////////
//
// The subcircuit's pin named szPinName, NULL if it has none.
//
//////////////////////////////////////////////////////////////////////////
static CPinView* FindPinView(CArrayTemplatePtr<CPinView>* papcPins, const char* szPinName)
{
	size		i;
	CPinView*	pcPin;

	for (i = 0; i < papcPins->NumElements(); i++)
	{
		pcPin = papcPins->GetPtr(i);
		if (StringCompare(pcPin->GetName(), szPinName) == 0)
		{
			return pcPin;
		}
	}
	return NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// Follows the subcircuit's pins after they've changed, as Logicim's
// instances do, while the simulations run.  In each simulation the
// instance's ports for a pin taken out, renamed or made wider or narrower
// are disconnected and freed and those for a new pin added; ports for
// pins that didn't change stay on their traces.  The instance is then
// measured and laid out again, in the box it has if pcFonts is NULL, and
// its new port views given their ports.  The editor rewires afterwards.
//
//////////////////////////////////////////////////////////////////////////
bool CSubcircuitInstanceView::UpdatePins(CCircuitFonts* pcFonts)
{
	CArrayTemplatePtr<CPinView>	apcPins;
	size						i;
	size						j;
	SViewPathComponent*			psComponent;
	CSubcircuitInstance*		pcInstance;
	CTimeline*					pcTimeline;
	char*						szPinName;
	CPinView*					pcPin;
	CPortView*					pcPortView;
	bool						bResult;

	if (mpcInstanceCircuitView == NULL)
	{
		return false;
	}

	apcPins.Init();
	GetCircuitPinViews(mpcInstanceCircuitView, &apcPins);
	bResult = true;
	for (i = 0; i < masComponents.NumElements(); i++)
	{
		psComponent = masComponents.Get(i);
		pcInstance = (CSubcircuitInstance*)psComponent->pcComponent;
		pcTimeline = psComponent->pcCircuitSimulation->GetTimeline();
		for (j = pcInstance->NumNamedPins(); j > 0; j--)
		{
			szPinName = pcInstance->GetPinName(j - 1);
			pcPin = FindPinView(&apcPins, szPinName);
			if ((pcPin == NULL) || (pcInstance->GetTracePorts(szPinName)->NumElements() != (size)pcPin->GetBitWidth()))
			{
				pcInstance->RemoveTracePorts(szPinName, pcTimeline);
			}
		}
		for (j = 0; j < apcPins.NumElements(); j++)
		{
			pcPin = apcPins.GetPtr(j);
			if (!pcInstance->HasTracePorts(pcPin->GetName()))
			{
				if (pcInstance->AddTracePorts(pcPin->GetName(), (size)pcPin->GetBitWidth()) == NULL)
				{
					bResult = false;
				}
			}
		}
	}
	apcPins.Kill();

	for (i = 0; i < mapcPortViews.NumElements(); i++)
	{
		pcPortView = mapcPortViews.GetPtr(i);
		SafeKill(pcPortView);
	}
	mapcPortViews.Kill();
	mapcPortViews.Init();
	mcShapes.Clear();
	masPins.Kill();
	masPins.Init();

	if (pcFonts != NULL)
	{
		MeasureLayout(pcFonts, mpcInstanceCircuitView, mszName.Text(), mszComment.Text(), msLayout.iPinSpacing, &msLayout);
	}
	SafeKill(mpcKeptPins);
	mbNameFollowed = false;
	LayOut(mpcInstanceCircuitView);

	for (i = 0; i < masComponents.NumElements(); i++)
	{
		psComponent = masComponents.Get(i);
		for (j = 0; j < mapcPortViews.NumElements(); j++)
		{
			bResult &= mapcPortViews.GetPtr(j)->Connect(psComponent->pcViewPath, psComponent->pcCircuitSimulation, psComponent->pcComponent);
		}
	}
	return bResult;
}


//////////////////////////////////////////////////////////////////////////
//
// Takes the subcircuit's type name after it's renamed, and draws it.  The
// box and pins aren't measured again here: see LayoutChanged.  True if the
// name changed.
//
//////////////////////////////////////////////////////////////////////////
bool CSubcircuitInstanceView::FollowTypeName(void)
{
	if ((mpcInstanceCircuitView == NULL) || mszTypeName.Equals(mpcInstanceCircuitView->GetTypeName()))
	{
		return false;
	}
	mszTypeName.Set(mpcInstanceCircuitView->GetTypeName());
	mcShapes.SetText(muiTypeText, mszTypeName.Text());
	CalculateBounds();
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// Whether measuring the instance again, with the subcircuit's name now
// (see FollowTypeName), would give it another box or move its texts: if
// so UpdatePins lays it out again, moving its pins.
//
//////////////////////////////////////////////////////////////////////////
bool CSubcircuitInstanceView::LayoutChanged(CCircuitFonts* pcFonts)
{
	SSubcircuitInstanceLayout	sLayout;

	if (mpcInstanceCircuitView == NULL)
	{
		return false;
	}
	MeasureLayout(pcFonts, mpcInstanceCircuitView, mszName.Text(), mszComment.Text(), msLayout.iPinSpacing, &sLayout);
	return !(sLayout.sBox.sMinimum == msLayout.sBox.sMinimum) || !(sLayout.sBox.sMaximum == msLayout.sBox.sMaximum) ||
		   (sLayout.fTypeY != msLayout.fTypeY) || (sLayout.fCommentY != msLayout.fCommentY) || (sLayout.fNameY != msLayout.fNameY);
}


//////////////////////////////////////////////////////////////////////////
//
// The side's pins between iOffset and iOpposite along it (Logicim's
// offsets), iSpacing apart, on the box's edge at iEdge across it, their ports facing out
// along (iOutX, iOutY).  Top and bottom pins run right to left along x
// and their edge is a y; left and right pins run down y and their edge is
// an x.
//
//////////////////////////////////////////////////////////////////////////
void CSubcircuitInstanceView::AddSidePins(SPinSide* psSide, int iOffset, int iOpposite, int iSpacing, int iEdge, int iOutX, int iOutY, ETextAlignment eAlignment, int iRightRotations)
{
	CArrayPinOffset		asOffsets;
	size				i;
	SPinOffset*			psOffset;

	asOffsets.Init();
	CalculatePinOffsets(&asOffsets, psSide, iOffset, iOpposite, iSpacing);
	for (i = 0; i < asOffsets.NumElements(); i++)
	{
		psOffset = asOffsets.Get(i);
		if (iOutY != 0)
		{
			AddPin(psOffset->pcPin, -psOffset->iOffset, iEdge, iOutX, iOutY, eAlignment, iRightRotations);
		}
		else
		{
			AddPin(psOffset->pcPin, iEdge, psOffset->iOffset, iOutX, iOutY, eAlignment, iRightRotations);
		}
	}
	asOffsets.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// A pin at (x, y) on the box's edge, as Logicim's SubcircuitPinView: its
// port a grid unit out along (iOutX, iOutY), a line or an inverting
// bubble out to it, its name half a unit in (turned right
// iRightRotations times) and, if it has one, a clock notch on the edge
// pointing in.
//
//////////////////////////////////////////////////////////////////////////
void CSubcircuitInstanceView::AddPin(CPinView* pcPin, int32 x, int32 y, int iOutX, int iOutY, ETextAlignment eAlignment, int iRightRotations)
{
	SFloat64Vec2			asNotch[3];
	SFloat64Vec2			sAlong;
	int32					iPortX;
	int32					iPortY;
	float64					fTextX;
	float64					fTextY;
	size					i;
	SComponentShape*		psShape;
	CArrayChars				aszPortNames;
	CChars					szPortName;
	SSubcircuitPinView*		psPin;

	iPortX = x + iOutX;
	iPortY = y + iOutY;
	fTextX = x - 0.5 * iOutX;
	fTextY = y - 0.5 * iOutY;

	mcShapes.AddText(fTextX, fTextY, pcPin->GetName(), CF_SansSerif, SUBCIRCUIT_TEXT_FONT_SIZE, eAlignment, iRightRotations);
	if (pcPin->IsInverting())
	{
		mcShapes.AddCircle(x + 0.5 * iOutX, y + 0.5 * iOutY, 0.5, false, true);
	}
	else
	{
		mcShapes.AddLine(iPortX, iPortY, x, y);
	}
	if (pcPin->IsClockNotch())
	{
		if (iOutY != 0)
		{
			sAlong.Init(0.5, 0);
		}
		else
		{
			sAlong.Init(0, -0.5);
		}
		asNotch[0].Init(x + sAlong.x, y + sAlong.y);
		asNotch[1].Init(fTextX, fTextY);
		asNotch[2].Init(x - sAlong.x, y - sAlong.y);
		psShape = mcShapes.AddPolygon(asNotch, 3, false, true);
		psShape->fLineWidth = PORT_CLOCK_NOTCH_WIDTH;
	}

	aszPortNames.Init();
	for (i = 0; i < (size)pcPin->GetBitWidth(); i++)
	{
		szPortName.Init(pcPin->GetName());
		szPortName.Append(' ');
		szPortName.Append(i);
		aszPortNames.Add(szPortName.Text());
		szPortName.Kill();
	}
	psPin = masPins.Add();
	psPin->pcPin = pcPin;
	psPin->pcPortView = AddPortView(&aszPortNames, iPortX, iPortY);
	aszPortNames.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Its circuit's name, "Board".
//
//////////////////////////////////////////////////////////////////////////
void CSubcircuitInstanceView::AppendPartName(CChars* pszDest)
{
	pszDest->Append(GetTypeName());
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
const char* CSubcircuitInstanceView::GetType(void)
{
	return "Subcircuit";
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
const char* CSubcircuitInstanceView::GetXMLName(void) const
{
	return "Subcircuit";
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CSubcircuitInstanceView::SaveXMLAttributes(CXMLWriter* pcWriter)
{
	CComponentView::SaveXMLAttributes(pcWriter);
	pcWriter->Attribute("type", mszTypeName.Text());
	if (!mszFile.Empty())
	{
		pcWriter->Attribute("file", mszFile.Text());
	}
	if (!mszComment.Empty())
	{
		pcWriter->Attribute("comment", mszComment.Text());
	}
	SaveXMLBox(pcWriter, &msLayout.sBox);
	pcWriter->Attribute("typeY", msLayout.fTypeY);
	if (!mszComment.Empty())
	{
		pcWriter->Attribute("commentY", msLayout.fCommentY);
	}
	if (!mszName.Empty())
	{
		pcWriter->Attribute("nameY", msLayout.fNameY);
	}
	if (msLayout.iPinSpacing != 1)
	{
		pcWriter->Attribute("pinSpacing", msLayout.iPinSpacing);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The pins it's laid out for, for a subcircuit in another file, which can
// change without the instance.
//
//////////////////////////////////////////////////////////////////////////
void CSubcircuitInstanceView::SaveXMLElements(CXMLWriter* pcWriter)
{
	CCircuitView*	pcPins;

	pcPins = (mpcKeptPins != NULL) ? mpcKeptPins : mpcInstanceCircuitView;
	if (!mszFile.Empty() && (pcPins != NULL))
	{
		pcPins->SavePinsXML(pcWriter);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The subcircuit is set afterwards, from the file or the type.  A file's
// path is as it was saved until ChangeFilePaths.
//
//////////////////////////////////////////////////////////////////////////
bool CSubcircuitInstanceView::LoadXML(CMarkupTag* pcTag)
{
	int32						x;
	int32						y;
	ERotation					eRotation;
	char*						szName;
	char*						szTypeName;
	char*						szComment;
	SSubcircuitInstanceLayout	sLayout;
	CMarkupTag*					pcPinsTag;

	if (!LoadXMLPlacement(pcTag, &x, &y, &eRotation, &szName))
	{
		return false;
	}
	szTypeName = pcTag->GetStringAttribute("type");
	if (StrEmpty(szTypeName))
	{
		return gcLogger.Error2(__METHOD__, " [", pcTag->GetName(), "] needs a type.", NULL);
	}
	szComment = pcTag->GetStringAttribute("comment");
	if (szComment == NULL)
	{
		szComment = (char*)"";
	}
	if (!LoadXMLBox(pcTag, &sLayout.sBox))
	{
		return false;
	}
	sLayout.fCommentY = 0;
	sLayout.fNameY = 0;
	if (!pcTag->GetFloat64Attribute("typeY", &sLayout.fTypeY) ||
		(!StrEmpty(szComment) && !pcTag->GetFloat64Attribute("commentY", &sLayout.fCommentY)) ||
		(!StrEmpty(szName) && !pcTag->GetFloat64Attribute("nameY", &sLayout.fNameY)))
	{
		return gcLogger.Error2(__METHOD__, " [", pcTag->GetName(), "] needs typeY, and commentY and nameY for its comment and name.", NULL);
	}
	sLayout.iPinSpacing = 1;
	if ((pcTag->GetStringAttribute("pinSpacing") != NULL) && (!pcTag->GetInt32Attribute("pinSpacing", &sLayout.iPinSpacing) || (sLayout.iPinSpacing < 1)))
	{
		return gcLogger.Error2(__METHOD__, " [", pcTag->GetName(), "]'s pinSpacing must be a whole number from 1.", NULL);
	}

	Init(x, y, eRotation, szName, szComment, szTypeName, &sLayout);
	if (!StrEmpty(pcTag->GetStringAttribute("file")))
	{
		SetFile(pcTag->GetStringAttribute("file"));
	}
	pcPinsTag = pcTag->GetTag("Pins");
	if (pcPinsTag != NULL)
	{
		mpcKeptPins = NewMalloc<CCircuitView>();
		mpcKeptPins->Init();
		if (!mpcKeptPins->LoadPinsXML(pcPinsTag))
		{
			Kill();
			return false;
		}
	}
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// Logicim's createComponent: a subcircuit instance in the path's
// subcircuit simulation with trace ports for every pin of the subcircuit
// (shown on the instance or not), and the subcircuit simulation its
// subcircuit is made in for the path through this instance.  If it fails
// before the view knows the instance, the instance (and its simulation)
// are taken out again; once the view knows it, it is left for
// DestroyComponent.
//
//////////////////////////////////////////////////////////////////////////
CCircuitComponent* CSubcircuitInstanceView::CreateComponent(CViewPath* pcViewPath, CCircuitSimulation* pcCircuitSimulation, CFamilyVoltageConfigurationStore* pcFamilies)
{
	CSubcircuitSimulation*			pcSimulation;
	CViewPath*						pcChild;
	CSubcircuitInstance*			pcInstance;
	CSubcircuitInstanceSimulation*	pcInstanceSimulation;
	CArrayTemplatePtr<CPinView>		apcPins;
	size							i;
	CPinView*						pcPin;
	bool							bResult;

	pcSimulation = CanCreateComponent(pcViewPath, pcCircuitSimulation);
	if (pcSimulation == NULL)
	{
		return NULL;
	}
	if (mpcInstanceCircuitView == NULL)
	{
		gcLogger.Error2(__METHOD__, " Instance [", mszName.Text(), "] has no subcircuit [", mszTypeName.Text(), "].", NULL);
		return NULL;
	}
	pcChild = pcViewPath->GetChild(this);
	if (pcChild == NULL)
	{
		return NULL;
	}

	pcInstance = &OTMalloc<CSubcircuitInstance>(pcSimulation, mszName.Text());
	apcPins.Init();
	GetCircuitPinViews(mpcInstanceCircuitView, &apcPins);
	bResult = true;
	for (i = 0; i < apcPins.NumElements(); i++)
	{
		pcPin = apcPins.GetPtr(i);
		if (pcInstance->AddTracePorts(pcPin->GetName(), (size)pcPin->GetBitWidth()) == NULL)
		{
			bResult = false;
		}
	}
	apcPins.Kill();
	if (!bResult)
	{
		//Nothing points to the instance yet, so removing it frees it.
		pcSimulation->GetCircuit()->Remove(pcInstance);
		return NULL;
	}

	pcInstanceSimulation = pcCircuitSimulation->AddInstanceSimulation(pcInstance);
	pcInstance->SetSubcircuitInstanceSimulation(pcInstanceSimulation);
	if (!pcChild->AddSubcircuitSimulation(pcInstanceSimulation))
	{
		//The instance goes first, as CCircuitView::DestroyComponent takes it out before its simulation.
		pcSimulation->GetCircuit()->Remove(pcInstance);
		pcCircuitSimulation->RemoveInstanceSimulation(pcInstanceSimulation);
		return NULL;
	}
	if (!PostCreateComponent(pcViewPath, pcCircuitSimulation, pcInstance))
	{
		return NULL;
	}
	return pcInstance;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
CCircuitInstanceView* CSubcircuitInstanceView::GetCircuitInstanceView(void)
{
	return this;
}


//////////////////////////////////////////////////////////////////////////
//
// NULL until the subcircuit is set.
//
//////////////////////////////////////////////////////////////////////////
CCircuitView* CSubcircuitInstanceView::GetInstanceCircuitView(void)
{
	return mpcInstanceCircuitView;
}


//////////////////////////////////////////////////////////////////////////
//
// The type name and, if it has one, the name in brackets.
//
//////////////////////////////////////////////////////////////////////////
void CSubcircuitInstanceView::AppendDescription(CChars* psz)
{
	psz->Append(mszTypeName);
	if (!mszName.Empty())
	{
		psz->Append(" (");
		psz->Append(mszName);
		psz->Append(")");
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Each shown pin's port view with the bus port view of the pin inside.
//
//////////////////////////////////////////////////////////////////////////
void CSubcircuitInstanceView::GetPinPortJoins(CArrayPinPortJoin* pasJoins)
{
	size				i;
	SSubcircuitPinView*	psPin;
	SPinPortJoin*		psJoin;

	for (i = 0; i < masPins.NumElements(); i++)
	{
		psPin = masPins.Get(i);
		psJoin = pasJoins->Add();
		psJoin->pcOutside = psPin->pcPortView;
		psJoin->pcInside = psPin->pcPin->GetPortView((size)0);
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
const char* CSubcircuitInstanceView::GetTypeName(void) const { return mszTypeName.Text(); }
const char* CSubcircuitInstanceView::GetComment(void) const { return mszComment.Text(); }
SSubcircuitInstanceLayout* CSubcircuitInstanceView::GetLayout(void) { return &msLayout; }
size CSubcircuitInstanceView::NumPins(void) const { return masPins.NumElements(); }
SSubcircuitPinView* CSubcircuitInstanceView::GetPin(size uiIndex) { return masPins.SafeGet(uiIndex); }


//////////////////////////////////////////////////////////////////////////
//
// NULL if the pin isn't shown on the instance.
//
//////////////////////////////////////////////////////////////////////////
SSubcircuitPinView* CSubcircuitInstanceView::GetPin(const char* szPinName)
{
	size				i;
	SSubcircuitPinView*	psPin;

	for (i = 0; i < masPins.NumElements(); i++)
	{
		psPin = masPins.Get(i);
		if (StringCompare(psPin->pcPin->GetName(), szPinName) == 0)
		{
			return psPin;
		}
	}
	return NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// The instance's pin for the subcircuit's pin view, NULL if it isn't one
// of its pins.
//
//////////////////////////////////////////////////////////////////////////
SSubcircuitPinView* CSubcircuitInstanceView::GetPin(CPinView* pcPin)
{
	size				i;
	SSubcircuitPinView*	psPin;

	for (i = 0; i < masPins.NumElements(); i++)
	{
		psPin = masPins.Get(i);
		if (psPin->pcPin == pcPin)
		{
			return psPin;
		}
	}
	return NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// The subcircuit it's an instance of, its name and its comment, as
// Logicim's SubcircuitInstanceProperties.  Its size comes from its
// subcircuit's pins.
//
//////////////////////////////////////////////////////////////////////////
void CSubcircuitInstanceView::GetProperties(CComponentProperties* pcProperties, SComponentPropertiesContext* psContext)
{
	pcProperties->AddText("subcircuitTypeName", mszTypeName.Text());
	CComponentView::GetProperties(pcProperties, psContext);
	pcProperties->AddText("comment", mszComment.Text());
	pcProperties->AddInteger("pinSpacing", msLayout.iPinSpacing, 1, SUBCIRCUIT_MAXIMUM_PIN_SPACING);
}


//////////////////////////////////////////////////////////////////////////
//
// The subcircuit a name in an instance's properties means: the one the
// instance replaced was of if it's that one's name, or else the circuit
// of the name in the file the instance is in, or else an included file's
// main circuit.  NULL if there's none.
//
//////////////////////////////////////////////////////////////////////////
static CCircuitView* FindNamedSubcircuit(const char* szTypeName, SComponentPropertiesContext* psContext)
{
	CCircuitView*	pcSubcircuit;
	size			i;

	if ((psContext->pcReplaced != NULL) && (psContext->pcReplaced->GetCircuitInstanceView() != NULL))
	{
		pcSubcircuit = psContext->pcReplaced->GetCircuitInstanceView()->GetInstanceCircuitView();
		//noinspection HelperBypassed: compares names, not paths, which IsSamePath compares as the system does.
		if (StringCompare(pcSubcircuit->GetTypeName(), szTypeName) == 0)
		{
			return pcSubcircuit;
		}
	}
	pcSubcircuit = psContext->pcCircuits->Get(psContext->pcCircuit->GetFile(), szTypeName);
	for (i = 1; (pcSubcircuit == NULL) && (i < psContext->pcCircuits->NumFiles()); i++)
	{
		pcSubcircuit = psContext->pcCircuits->GetMain(psContext->pcCircuits->GetFile(i));
		if (StringCompare(pcSubcircuit->GetTypeName(), szTypeName) != 0)
		{
			pcSubcircuit = NULL;
		}
	}
	return pcSubcircuit;
}


//////////////////////////////////////////////////////////////////////////
//
// An instance of the subcircuit named (see FindNamedSubcircuit), measured
// again with the fonts.  A subcircuit that holds the circuit the
// instance is in mustn't be named (see CCircuitEditor::SetProperties).
//
//////////////////////////////////////////////////////////////////////////
bool CSubcircuitInstanceView::InitFromProperties(int32 x, int32 y, ERotation eRotation, CComponentProperties* pcProperties, SComponentPropertiesContext* psContext)
{
	CCircuitView*	pcSubcircuit;
	const char*		szTypeName;

	szTypeName = pcProperties->GetText("subcircuitTypeName", "");
	pcSubcircuit = FindNamedSubcircuit(szTypeName, psContext);
	if (pcSubcircuit == NULL)
	{
		return gcLogger.Error2(__METHOD__, " There is no subcircuit [", szTypeName, "].", NULL);
	}
	Init(x, y, eRotation, pcProperties->GetText("name", ""), pcProperties->GetText("comment", ""), pcSubcircuit, psContext->pcFonts, (int32)pcProperties->GetInteger("pinSpacing", 1));
	return true;
}
