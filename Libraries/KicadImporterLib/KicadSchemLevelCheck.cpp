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
#include <float.h>
#include "MicroprocessorLib/FamilyVoltageConfigurationStore.h"
#include "MicroprocessorLib/PartDatasheets.h"
#include "MicroprocessorLib/Voltage.h"
#include "LogicimLib/Logic74Parts.h"
#include "KicadSchemLogicFunction.h"
#include "KicadSchemSupplyNames.h"
#include "KicadSchemLogicPins.h"
#include "KicadSchemLevelCheck.h"


//An input may have a little more than its supply: the datasheets say 0.3V to 0.5V.
#define KICAD_SCHEM_INPUT_OVER_SUPPLY	0.31f

//Two levels that are less than this apart are the same.
#define KICAD_SCHEM_SAME_LEVEL			0.01f

//A series resistor of up to this many ohms passes a level on: more may be half of a divider.
#define KICAD_SCHEM_MOST_SERIES_OHMS	330.0

//What a bipolar output's high is below its supply with nothing to drive: an ABT's, an F's or an LS's is about 3.6V of 5V.
#define KICAD_SCHEM_TTL_HIGH_DROP		1.4f

//What a level translator's control inputs may have, whatever its supplies are.
#define KICAD_SCHEM_TRANSLATOR_CONTROL	5.5f


//////////////////////////////////////////////////////////////////////////
//
// Makes psHigh the other, or fMost if that's less, if it's lower, or with
// bHigher if it's higher.  True if it changed.
//
//////////////////////////////////////////////////////////////////////////
static bool TakeKicadSchemHigh(SKicadSchemHigh* psHigh, SKicadSchemHigh* psOther, float32 fMost, bool bHigher)
{
	float32	fVoltage;
	float32	fMore;

	//Tested before it's compared: the fast floating point it's compiled with may take fMost for a NaN.
	if (!IsVoltage(psOther->fVoltage))
	{
		return false;
	}
	fVoltage = (psOther->fVoltage > fMost) ? fMost : psOther->fVoltage;
	fMore = bHigher ? fVoltage - psHigh->fVoltage : psHigh->fVoltage - fVoltage;
	if (IsVoltage(psHigh->fVoltage) && (fMore <= KICAD_SCHEM_SAME_LEVEL))
	{
		return false;
	}
	*psHigh = *psOther;
	psHigh->fVoltage = fVoltage;
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// 'A' or 'B' if the pin is a bit of that side of a transceiver by its name,
// "A0" or "1B7", and 0 if it isn't.
//
//////////////////////////////////////////////////////////////////////////
static char GetKicadSchemTransceiverSide(const char* szName)
{
	size	uiDigits;

	uiDigits = strspn(szName, "0123456789");
	return (((szName[uiDigits] == 'A') || (szName[uiDigits] == 'B')) && IsKicadSchemDigit(szName[uiDigits + 1])) ? szName[uiDigits] : '\0';
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLevelCheck::Init(CKicadSchemDesign* pcDesign, CKicadSchemSupplyCheck* pcSupplies, CKicadSchemDriverCheck* pcDrivers, CFamilyVoltageConfigurationStore* pcFamilies, CKicadSchemFaults* pcFaults)
{
	mpcDesign = pcDesign;
	mpcSupplies = pcSupplies;
	mpcDrivers = pcDrivers;
	mpcFamilies = pcFamilies;
	mpcFaults = pcFaults;
	masChips.Init();
	masLevels.Init();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLevelCheck::Kill(void)
{
	masLevels.Kill();
	masChips.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The supplies and drivers are checked before (CKicadSchemDriverCheck::Check).
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLevelCheck::Check(void)
{
	size	i;

	FindChips();
	FindSupplyLevels();
	FindPullUps();
	for (i = 0; i < masChips.NumElements(); i++)
	{
		FindOutputLevels(masChips.Get(i));
	}
	while (FollowLevels())
	{
	}
	for (i = 0; i < masChips.NumElements(); i++)
	{
		CheckSupplies(masChips.Get(i));
		CheckLows(masChips.Get(i));
		CheckHighs(masChips.Get(i));
	}
	CheckPullUps();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLevelCheck::FindChips(void)
{
	SKicadSchemLevelChip*	psChip;
	size					i;

	psChip = NULL;
	for (i = 0; i < mpcDrivers->NumPins(); i++)
	{
		if ((psChip == NULL) || (CompareKicadSchemPinSymbols(mpcDrivers->GetPin(psChip->uiFirst)->psPin, mpcDrivers->GetPin(i)->psPin) != 0))
		{
			psChip = masChips.Add();
			psChip->uiFirst = i;
			psChip->uiNumPins = 0;
		}
		psChip->uiNumPins++;
	}
	for (i = 0; i < masChips.NumElements(); i++)
	{
		FindChip(masChips.Get(i));
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The chip's datasheet, family and supplies.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLevelCheck::FindChip(SKicadSchemLevelChip* psChip)
{
	SKicadSchemDesignPin*	psPin;
	CChars					szFamily;
	CChars					szPartType;
	const char*				szValue;
	float32*				pfSupply;
	float32					fSupply;
	char					cSide;
	bool					bSideA;
	bool					bSideB;
	size					i;

	szValue = mpcDrivers->GetPin(psChip->uiFirst)->psPin->pcSymbol->GetValue();
	psChip->psDatasheet = FindPartDatasheet(szValue);
	psChip->pcFamily = NULL;
	psChip->bSwitch = false;
	szFamily.Init();
	szPartType.Init();
	if (ParseKicadSchemLogic74Part(szValue, &szFamily, &szPartType) || (ParseKicadSchemLogicFunction(szValue, &szFamily, &szPartType) != KSLF_None))
	{
		psChip->pcFamily = (mpcFamilies != NULL) ? mpcFamilies->GetPart(szFamily.Text(), szPartType.Text()) : NULL;
		psChip->bSwitch = FindLogic74BareFamily(szFamily.Text()) != NULL;
	}
	szPartType.Kill();
	szFamily.Kill();

	bSideA = false;
	bSideB = false;
	psChip->fSupply = NoVoltage();
	psChip->fOtherSupply = NoVoltage();
	for (i = 0; i < psChip->uiNumPins; i++)
	{
		psPin = mpcDrivers->GetPin(psChip->uiFirst + i)->psPin;
		fSupply = mpcSupplies->GetVoltage(psPin->uiNet);
		if (IsKicadSchemSupplyPin(psPin) && IsVoltage(fSupply) && (fSupply > 0))
		{
			pfSupply = IsOtherSide(psChip, psPin, &cSide) ? &psChip->fOtherSupply : &psChip->fSupply;
			*pfSupply = IsVoltage(*pfSupply) ? *pfSupply : fSupply;
		}
		cSide = GetKicadSchemTransceiverSide(psPin->pcPin->GetName());
		bSideA |= cSide == 'A';
		bSideB |= cSide == 'B';
	}
	psChip->bTransceiver = (psChip->pcFamily != NULL) && bSideA && bSideB;
}


//////////////////////////////////////////////////////////////////////////
//
// Whether the pin is of a level translator's second supply, by its datasheet's
// name for it: "VCCB", "1B0" or "B1".  *pcSide is 'A' or 'B' for a supply or data
// pin of either side, and 0 for a control pin or a part of one supply.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemLevelCheck::IsOtherSide(SKicadSchemLevelChip* psChip, SKicadSchemDesignPin* psPin, char* pcSide)
{
	CChars		szNames;
	const char*	sz;

	*pcSide = '\0';
	if ((psChip->psDatasheet == NULL) || (psChip->psDatasheet->sVoltages.fOtherSupplyMost == 0) || !psChip->psDatasheet->GetPin(psPin->pcPin->GetNumber(), &szNames))
	{
		return false;
	}
	sz = szNames.Text();
	sz += (strncmp(sz, "VCC", 3) == 0) ? 3 : 0;
	sz += strspn(sz, "0123456789");
	*pcSide = ((sz[0] == 'A') || (sz[0] == 'B')) ? sz[0] : '\0';
	szNames.Kill();
	return *pcSide == 'B';
}


//////////////////////////////////////////////////////////////////////////
//
// The supply that the pin's levels are of, NaN if it isn't known.
//
//////////////////////////////////////////////////////////////////////////
float32 CKicadSchemLevelCheck::GetSupply(SKicadSchemLevelChip* psChip, SKicadSchemDesignPin* psPin)
{
	char	cSide;

	return IsOtherSide(psChip, psPin, &cSide) ? psChip->fOtherSupply : psChip->fSupply;
}


//////////////////////////////////////////////////////////////////////////
//
// The chip's pin and the supply that its levels are of, NaN if that's not known.
//
//////////////////////////////////////////////////////////////////////////
SKicadSchemDrivePin* CKicadSchemLevelCheck::GetPin(SKicadSchemLevelChip* psChip, size uiIndex, float32* pfSupply)
{
	SKicadSchemDrivePin*	psDrive;

	psDrive = mpcDrivers->GetPin(psChip->uiFirst + uiIndex);
	*pfSupply = GetSupply(psChip, psDrive->psPin);
	return psDrive;
}


//////////////////////////////////////////////////////////////////////////
//
// The highs that supplies give the nets they are.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLevelCheck::FindSupplyLevels(void)
{
	SKicadSchemLevels*	psLevels;
	SKicadSchemHigh		sHigh;
	EKicadSchemPart		ePart;
	size				i;
	size				j;

	sHigh.psPin = NULL;
	sHigh.bPull = false;
	sHigh.fVoltage = NoVoltage();
	for (i = 0; i < mpcDesign->NumNets(); i++)
	{
		psLevels = masLevels.Add();
		psLevels->bOutside = false;
		for (j = 0; j < mpcDesign->GetNet(i)->uiNumPins; j++)
		{
			ePart = mpcDesign->GetNetPin(i, j)->ePart;
			psLevels->bOutside |= (ePart == KSP_Outside) || (ePart == KSP_Transistor) || (ePart == KSP_Switch);
		}
		psLevels->sLeast = sHigh;
		psLevels->sMost = sHigh;
		psLevels->sPull = sHigh;
		if (mpcSupplies->IsSupply(i) && !mpcSupplies->IsGround(i) && (mpcSupplies->GetVoltage(i) > 0))
		{
			psLevels->sLeast.fVoltage = mpcSupplies->GetVoltage(i);
			psLevels->sMost = psLevels->sLeast;
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The highs of the nets that resistors pull up to supplies.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLevelCheck::FindPullUps(void)
{
	SKicadSchemDesignResistor*	psResistor;
	SKicadSchemLevels*			psLevels;
	SKicadSchemHigh				sHigh;
	size						i;
	size						j;

	sHigh.psPin = NULL;
	sHigh.bPull = true;
	for (i = 0; i < mpcDesign->NumResistors(); i++)
	{
		psResistor = mpcDesign->GetResistor(i);
		for (j = 0; j < 2; j++)
		{
			if (IsPullUp(psResistor, j))
			{
				sHigh.fVoltage = mpcSupplies->GetVoltage(psResistor->auiNets[1 - j]);
				psLevels = masLevels.Get(psResistor->auiNets[j]);
				TakeKicadSchemHigh(&psLevels->sPull, &sHigh, sHigh.fVoltage, false);
				TakeKicadSchemHigh(&psLevels->sMost, &sHigh, sHigh.fVoltage, true);
			}
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Whether the resistor pulls the net of that end up to the supply on its other.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemLevelCheck::IsPullUp(SKicadSchemDesignResistor* psResistor, size uiEnd)
{
	size	uiNet;
	size	uiSupply;

	uiNet = psResistor->auiNets[uiEnd];
	uiSupply = psResistor->auiNets[1 - uiEnd];
	return mpcSupplies->IsSupply(uiSupply) && !mpcSupplies->IsSupply(uiNet) && !mpcSupplies->IsGround(uiNet) && (mpcSupplies->GetVoltage(uiSupply) > 0);
}


//////////////////////////////////////////////////////////////////////////
//
// Whether the pin's name is only an output's: "Q0", "1Y0".
//
//////////////////////////////////////////////////////////////////////////
static bool IsKicadSchemOutputName(const char* szName)
{
	size	uiDigits;

	uiDigits = strspn(szName, "~{0123456789");
	return (szName[uiDigits] == 'Q') || (szName[uiDigits] == 'Y');
}


//////////////////////////////////////////////////////////////////////////
//
// Whether the pin can drive its net high.  A symbol may call a transceiver's
// pins passive.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemLevelCheck::IsOutput(SKicadSchemLevelChip* psChip, SKicadSchemDrivePin* psDrive)
{
	EKicadSchemPinType	eType;
	bool				bPassive;

	eType = psDrive->psPin->pcPin->GetType();
	bPassive = (eType == KSPT_Passive) && psChip->bTransceiver && (GetKicadSchemTransceiverSide(psDrive->psPin->pcPin->GetName()) != '\0');
	return (psDrive->eDrive == KSDR_Always) || ((psDrive->eDrive == KSDR_Sometimes) && (IsKicadSchemDrivingPinType(eType) || bPassive));
}


//////////////////////////////////////////////////////////////////////////
//
// Whether the pin takes a digital level.  The symbols call a transceiver's, a
// memory's or a processor's data pins tri-state, or passive, which a latch's
// outputs are too.  A bus switch's pins pass any level.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemLevelCheck::IsInput(SKicadSchemLevelChip* psChip, SKicadSchemDrivePin* psDrive)
{
	EKicadSchemPinType	eType;

	if (psChip->bSwitch || (psDrive->eDrive != KSDR_Sometimes))
	{
		return psDrive->eDrive == KSDR_Input;
	}
	eType = psDrive->psPin->pcPin->GetType();
	return (eType == KSPT_Bidirectional) || (((eType == KSPT_TriState) || (eType == KSPT_Passive)) && !IsKicadSchemOutputName(psDrive->psPin->pcPin->GetName()));
}


//////////////////////////////////////////////////////////////////////////
//
// The highs that the chip's outputs give their nets.  The most is its supply,
// but a TTL output's, whose high is far below it, is two diodes' drops less.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLevelCheck::FindOutputLevels(SKicadSchemLevelChip* psChip)
{
	SKicadSchemDrivePin*	psDrive;
	SKicadSchemLevels*		psLevels;
	SKicadSchemHigh			sHigh;
	float32					fSupply;
	bool					bTTL;
	size					i;

	for (i = 0; (i < psChip->uiNumPins) && !psChip->bSwitch; i++)
	{
		psDrive = GetPin(psChip, i, &fSupply);
		if (!IsOutput(psChip, psDrive) || !IsVoltage(fSupply) || mpcSupplies->IsSupply(psDrive->psPin->uiNet) || mpcSupplies->IsGround(psDrive->psPin->uiNet))
		{
			continue;
		}
		sHigh.psPin = psDrive->psPin;
		sHigh.bPull = false;
		sHigh.fVoltage = (psChip->psDatasheet != NULL) ? psChip->psDatasheet->sVoltages.GetOutputHigh(fSupply) : 0.0f;
		if ((sHigh.fVoltage == 0) && (psChip->pcFamily != NULL))
		{
			sHigh.fVoltage = psChip->pcFamily->GetVoltageOut(true, fSupply);
		}
		if (sHigh.fVoltage > 0)
		{
			psLevels = masLevels.Get(psDrive->psPin->uiNet);
			TakeKicadSchemHigh(&psLevels->sLeast, &sHigh, fSupply, false);
			bTTL = (psChip->pcFamily != NULL) && (sHigh.fVoltage < fSupply - KICAD_SCHEM_TTL_HIGH_DROP);
			sHigh.fVoltage = bTTL ? fSupply - KICAD_SCHEM_TTL_HIGH_DROP : fSupply;
			TakeKicadSchemHigh(&psLevels->sMost, &sHigh, fSupply, true);
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Passes each net's highs on, through the bus switches and small resistors on it.
// True if any changed.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemLevelCheck::FollowLevels(void)
{
	SKicadSchemDesignResistor*	psResistor;
	SKicadSchemLevels*			psLevels1;
	SKicadSchemLevels*			psLevels2;
	bool						bChanged;
	size						i;
	size						j;

	bChanged = false;
	for (i = 0; i < masChips.NumElements(); i++)
	{
		bChanged |= masChips.Get(i)->bSwitch && FollowSwitch(masChips.Get(i));
	}
	for (i = 0; i < mpcDesign->NumResistors(); i++)
	{
		psResistor = mpcDesign->GetResistor(i);
		for (j = 0; (j < 2) && !psResistor->bBussed && (psResistor->fOhms <= KICAD_SCHEM_MOST_SERIES_OHMS); j++)
		{
			psLevels1 = masLevels.Get(psResistor->auiNets[j]);
			psLevels2 = masLevels.Get(psResistor->auiNets[1 - j]);
			if (!mpcSupplies->IsSupply(psResistor->auiNets[0]) && !mpcSupplies->IsSupply(psResistor->auiNets[1]) && !mpcSupplies->IsGround(psResistor->auiNets[0]) && !mpcSupplies->IsGround(psResistor->auiNets[1]))
			{
				bChanged |= TakeKicadSchemHigh(&psLevels2->sLeast, &psLevels1->sLeast, FLT_MAX, false);
				bChanged |= TakeKicadSchemHigh(&psLevels2->sMost, &psLevels1->sMost, FLT_MAX, true);
			}
		}
	}
	return bChanged;
}


//////////////////////////////////////////////////////////////////////////
//
// A bus switch passes no more than its family's high.  The pins of one side are
// taken to be of one voltage, so any of its nets' highs may be any other's.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemLevelCheck::FollowSwitch(SKicadSchemLevelChip* psChip)
{
	SKicadSchemLevels	sAll;
	SKicadSchemDrivePin*	psDrive;
	SKicadSchemLevels*	psLevels;
	float32				fMost;
	bool				bChanged;
	size				i;
	size				iPass;

	if (!IsVoltage(psChip->fSupply) || (psChip->pcFamily == NULL))
	{
		return false;
	}
	fMost = psChip->pcFamily->GetVoltageOut(true, psChip->fSupply);
	sAll.sLeast.fVoltage = NoVoltage();
	sAll.sMost.fVoltage = NoVoltage();
	bChanged = false;
	for (iPass = 0; iPass < 2; iPass++)
	{
		for (i = 0; i < psChip->uiNumPins; i++)
		{
			psDrive = mpcDrivers->GetPin(psChip->uiFirst + i);
			if ((psDrive->eDrive < KSDR_Sometimes) || mpcSupplies->IsSupply(psDrive->psPin->uiNet) || mpcSupplies->IsGround(psDrive->psPin->uiNet))
			{
				continue;
			}
			psLevels = masLevels.Get(psDrive->psPin->uiNet);
			if (iPass == 0)
			{
				TakeKicadSchemHigh(&sAll.sLeast, &psLevels->sLeast, fMost, false);
				TakeKicadSchemHigh(&sAll.sMost, &psLevels->sMost, fMost, true);
			}
			else
			{
				bChanged |= TakeKicadSchemHigh(&psLevels->sLeast, &sAll.sLeast, fMost, false);
				bChanged |= TakeKicadSchemHigh(&psLevels->sMost, &sAll.sMost, fMost, true);
			}
		}
	}
	return bChanged;
}


//////////////////////////////////////////////////////////////////////////
//
// A supply pin on a voltage the part doesn't work at.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLevelCheck::CheckSupplies(SKicadSchemLevelChip* psChip)
{
	const SPartVoltages*	psVoltages;
	SKicadSchemDesignPin*	psPin;
	char					szText[160];
	float32					fSupply;
	float32					fMost;
	char					cSide;
	size					i;

	psVoltages = (psChip->psDatasheet != NULL) ? &psChip->psDatasheet->sVoltages : NULL;
	for (i = 0; (i < psChip->uiNumPins) && (psVoltages != NULL) && (psVoltages->fSupplyMost > 0); i++)
	{
		psPin = mpcDrivers->GetPin(psChip->uiFirst + i)->psPin;
		fSupply = mpcSupplies->GetVoltage(psPin->uiNet);
		if (!IsKicadSchemSupplyPin(psPin) || !IsVoltage(fSupply) || (fSupply <= 0))
		{
			continue;
		}
		fMost = IsOtherSide(psChip, psPin, &cSide) ? psVoltages->fOtherSupplyMost : psVoltages->fSupplyMost;
		if ((fSupply < psVoltages->fSupplyLeast) || (fSupply > fMost))
		{
			snprintf(szText, sizeof(szText), "its %s is on %.3gV, and a %s takes %.3gV to %.3gV", psPin->pcPin->GetName(), fSupply, psChip->psDatasheet->szPart, psVoltages->fSupplyLeast, fMost);
			mpcFaults->Add(KSF_SupplyOutOfRange, mpcDesign, psPin, szText);
			return;
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The inputs whose high may not be one.  An input of a 74 series part needs
// its family's.  A passive pin on a supply may be a DAC's reference.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLevelCheck::CheckLows(SKicadSchemLevelChip* psChip)
{
	SKicadSchemDrivePin*	psDrive;
	SKicadSchemLevels*		psLevels;
	SKicadSchemHigh*		psHigh;
	SKicadSchemHigh*		psFirstHigh;
	SKicadSchemDesignPin*	psFirst;
	float32					fSupply;
	float32					fNeeds;
	float32					fFirstNeeds;
	size					uiNumPins;
	size					i;

	psFirst = NULL;
	psFirstHigh = NULL;
	fFirstNeeds = 0;
	uiNumPins = 0;
	for (i = 0; i < psChip->uiNumPins; i++)
	{
		psDrive = GetPin(psChip, i, &fSupply);
		if (!IsInput(psChip, psDrive) || !IsVoltage(fSupply) || ((psDrive->psPin->pcPin->GetType() == KSPT_Passive) && mpcSupplies->IsSupply(psDrive->psPin->uiNet)))
		{
			continue;
		}
		fNeeds = (psChip->psDatasheet != NULL) ? psChip->psDatasheet->sVoltages.GetInputHigh(fSupply) : 0.0f;
		if ((fNeeds == 0) && (psChip->pcFamily != NULL))
		{
			fNeeds = psChip->pcFamily->GetHighVoltageIn(fSupply);
		}
		psLevels = masLevels.Get(psDrive->psPin->uiNet);
		psHigh = IsVoltage(psLevels->sLeast.fVoltage) ? &psLevels->sLeast : &psLevels->sPull;
		if ((fNeeds > 0) && IsVoltage(psHigh->fVoltage) && (!psHigh->bPull || !psLevels->bOutside) && (psHigh->fVoltage < fNeeds - KICAD_SCHEM_SAME_LEVEL))
		{
			uiNumPins++;
			if (psFirst == NULL)
			{
				psFirst = psDrive->psPin;
				psFirstHigh = psHigh;
				fFirstNeeds = fNeeds;
			}
		}
	}
	if (psFirst != NULL)
	{
		AddFault(KSF_HighTooLow, psFirst, " needs ", fFirstNeeds, " for a high, and ", psFirstHigh, uiNumPins);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The inputs that may be given more than they can have.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLevelCheck::CheckHighs(SKicadSchemLevelChip* psChip)
{
	SKicadSchemDrivePin*	psDrive;
	SKicadSchemDesignPin*	psFirst;
	SKicadSchemHigh*		psHigh;
	float32					fSupply;
	float32					fMost;
	float32					fFirstMost;
	size					uiNumPins;
	char					cSide;
	size					i;

	psFirst = NULL;
	fFirstMost = 0;
	uiNumPins = 0;
	for (i = 0; (i < psChip->uiNumPins) && (psChip->psDatasheet != NULL); i++)
	{
		psDrive = GetPin(psChip, i, &fSupply);
		if (!IsInput(psChip, psDrive) || !IsVoltage(fSupply))
		{
			continue;
		}
		IsOtherSide(psChip, psDrive->psPin, &cSide);
		fMost = psChip->psDatasheet->sVoltages.fInputMost;
		if ((psChip->psDatasheet->sVoltages.fOtherSupplyMost > 0) && (cSide == '\0'))
		{
			fMost = KICAD_SCHEM_TRANSLATOR_CONTROL;
		}
		fMost = (fMost > 0) ? fMost : fSupply;
		psHigh = &masLevels.Get(psDrive->psPin->uiNet)->sMost;
		if (IsVoltage(psHigh->fVoltage) && (psHigh->fVoltage > fMost + KICAD_SCHEM_INPUT_OVER_SUPPLY))
		{
			uiNumPins++;
			if (psFirst == NULL)
			{
				psFirst = psDrive->psPin;
				fFirstMost = fMost;
			}
		}
	}
	if (psFirst != NULL)
	{
		AddFault(KSF_HighTooHigh, psFirst, " takes ", fFirstMost, " at most, and ", &masLevels.Get(psFirst->uiNet)->sMost, uiNumPins);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The pull-ups whose nets are driven higher than the supply they go to.  A
// network is one resistor symbol, whose resistors are together: one fault.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLevelCheck::CheckPullUps(void)
{
	SKicadSchemDesignResistor*	psResistor;
	SKicadSchemDesignResistor*	psFirst;
	SKicadSchemHigh*			psHigh;
	size						uiFirstEnd;
	size						uiNumEnds;
	size						i;
	size						j;

	psFirst = NULL;
	uiFirstEnd = 0;
	uiNumEnds = 0;
	for (i = 0; i < mpcDesign->NumResistors(); i++)
	{
		psResistor = mpcDesign->GetResistor(i);
		if ((uiNumEnds > 0) && ((psResistor->pcSymbol != psFirst->pcSymbol) || (psResistor->uiPlace != psFirst->uiPlace)))
		{
			AddPullUpFault(psFirst, uiFirstEnd, uiNumEnds);
			uiNumEnds = 0;
		}
		for (j = 0; j < 2; j++)
		{
			psHigh = &masLevels.Get(psResistor->auiNets[j])->sMost;
			if (IsPullUp(psResistor, j) && IsVoltage(psHigh->fVoltage) && (psHigh->fVoltage > mpcSupplies->GetVoltage(psResistor->auiNets[1 - j]) + KICAD_SCHEM_INPUT_OVER_SUPPLY))
			{
				psFirst = (uiNumEnds == 0) ? psResistor : psFirst;
				uiFirstEnd = (uiNumEnds == 0) ? j : uiFirstEnd;
				uiNumEnds++;
			}
		}
	}
	if (uiNumEnds > 0)
	{
		AddPullUpFault(psFirst, uiFirstEnd, uiNumEnds);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// At the resistor's pin on the net it pulls up.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLevelCheck::AddPullUpFault(SKicadSchemDesignResistor* psResistor, size uiEnd, size uiNumEnds)
{
	SKicadSchemDesignPin*	psPin;
	SKicadSchemHigh*		psHigh;
	CChars					szText;
	char					szVoltage[32];
	size					uiNet;
	size					i;

	uiNet = psResistor->auiNets[uiEnd];
	psHigh = &masLevels.Get(uiNet)->sMost;
	for (i = 0; i < mpcDesign->GetNet(uiNet)->uiNumPins; i++)
	{
		psPin = mpcDesign->GetNetPin(uiNet, i);
		if ((psPin->pcSymbol == psResistor->pcSymbol) && (psPin->uiPlace == psResistor->uiPlace))
		{
			snprintf(szVoltage, sizeof(szVoltage), "%.3gV", mpcSupplies->GetVoltage(psResistor->auiNets[1 - uiEnd]));
			szText.Init("it pulls ");
			szText.Append(psPin->pcNet->GetName());
			szText.Append(" up to ");
			szText.Append(szVoltage);
			szText.Append(", and ");
			AppendHigh(psHigh, psPin->uiPlace, uiNumEnds, &szText);
			mpcFaults->Add(KSF_PullUpTooLow, mpcDesign, psPin, szText.Text());
			szText.Kill();
			return;
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// What gives the high, as it's told of from uiFromPlace, and how many pins are
// so.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLevelCheck::AppendHigh(SKicadSchemHigh* psHigh, size uiFromPlace, size uiNumPins, CChars* pszText)
{
	char	szVoltage[32];

	if (psHigh->psPin != NULL)
	{
		mpcDesign->AppendPin(psHigh->psPin, uiFromPlace, pszText);
	}
	else
	{
		pszText->Append(psHigh->bPull ? "a pull-up" : "a supply");
	}
	snprintf(szVoltage, sizeof(szVoltage), " gives it %.3gV", psHigh->fVoltage);
	pszText->Append(szVoltage);
	if (uiNumPins > 1)
	{
		pszText->Append(", one of ");
		pszText->Append(uiNumPins);
		pszText->Append(" pins");
	}
}


//////////////////////////////////////////////////////////////////////////
//
// One fault for the chip, of its first pin and how many more there are.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLevelCheck::AddFault(EKicadSchemFault eFault, SKicadSchemDesignPin* psPin, const char* szNeeds, float32 fNeeds, const char* szAfter, SKicadSchemHigh* psHigh, size uiNumPins)
{
	CChars	szText;
	char	szVoltage[32];

	szText.Init("its ");
	szText.Append(psPin->pcPin->GetName());
	szText.Append(szNeeds);
	snprintf(szVoltage, sizeof(szVoltage), "%.3gV", fNeeds);
	szText.Append(szVoltage);
	szText.Append(szAfter);
	AppendHigh(psHigh, psPin->uiPlace, uiNumPins, &szText);
	mpcFaults->Add(eFault, mpcDesign, psPin, szText.Text());
	szText.Kill();
}

