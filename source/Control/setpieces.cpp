#include "setpieces.h"
#include "../Maths/Maths.h"

Int32 CSetPieces::NumSetPieces;
bool CSetPieces::bDebug;
CSetPiece CSetPieces::aSetPieces[NUM_SETPIECES];

void CSetPieces::Init()
{
    NumSetPieces = 0;
    bDebug = false;
}

void CSetPieces::AddOne(UInt8 Type, CVector2D ActivationAreaMin, CVector2D ActivationAreaMax,
                        CVector2D GenerationCoors1, CVector2D HelperPoint1, CVector2D GenerationCoors2,
                        CVector2D HelperPoint2)
{
    if (NumSetPieces < NUM_SETPIECES)
    {
        aSetPieces[NumSetPieces].Type = Type;
        aSetPieces[NumSetPieces].SetActivationAreaMin(CVector2D(CMaths::Min(ActivationAreaMin.x, ActivationAreaMax.x),
                                                                CMaths::Min(ActivationAreaMin.y, ActivationAreaMax.y)));
        aSetPieces[NumSetPieces].SetActivationAreaMax(CVector2D(CMaths::Max(ActivationAreaMin.x, ActivationAreaMax.x),
                                                                CMaths::Max(ActivationAreaMin.y, ActivationAreaMax.y)));
        aSetPieces[NumSetPieces].SetGenerationCoors1(GenerationCoors1);
        aSetPieces[NumSetPieces].SetHelperPoint1(HelperPoint1);
        aSetPieces[NumSetPieces].SetGenerationCoors2(GenerationCoors2);
        aSetPieces[NumSetPieces].SetHelperPoint2(HelperPoint2);
        NumSetPieces++;
    }
}
