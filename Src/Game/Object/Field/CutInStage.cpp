#include"CutInStage.h"
#include<tchar.h>

static const char* CUTIN_STAGE_PATH = "Data/Models/CutIn/CutInStage.mv1";

//ロード
void CutInStage::Load()
{
	if (m_hndl != -1)
	{
		return;
	}
	//ファイルが無いときは読み込まない(MV1LoadModelは失敗すると-1を返す)
	if (FileRead_size(CUTIN_STAGE_PATH) <= 0)
	{
		return;
	}
	m_hndl = MV1LoadModel(CUTIN_STAGE_PATH);
	if (m_hndl == -1)
	{
		return;
	}

	//花畑は「十字に組んだ板」を何千枚も重ねているので、両面とも見えるようにする
	int meshNum = MV1GetMeshNum(m_hndl);
	for (int i = 0; i < meshNum; i++)
	{
		MV1SetMeshBackCulling(m_hndl, i, DX_CULLING_NONE);
	}
	//花のマテリアルは半透明で描くと重なり順がおかしくなるので、
	//アルファテスト(半分より濃い所だけ描く)にして、普通の物と同じように描く
	int materialNum = MV1GetMaterialNum(m_hndl);
	for (int i = 0; i < materialNum; i++)
	{
		const TCHAR* name = MV1GetMaterialName(m_hndl, i);
		if (name != NULL && _tcsstr(name, _T("Flower")) != NULL)
		{
			MV1SetMaterialDrawAlphaTest(m_hndl, i, TRUE, DX_CMP_GREATER, 128);
			MV1SetMaterialDrawBlendMode(m_hndl, i, DX_BLENDMODE_NOBLEND);
		}
	}
}

//更新(キャラのモデルと同じ位置・向き・大きさに置く)
void CutInStage::Update(const MATRIX& charMatrix)
{
	if (m_hndl == -1)
	{
		return;
	}
	MV1SetMatrix(m_hndl, charMatrix);
}

//描画
void CutInStage::Draw()
{
	if (m_hndl == -1)
	{
		return;
	}
	//ライトを切ると、テクスチャの色がそのまま出る(星空が暗くならない)
	SetUseLighting(FALSE);
	MV1DrawModel(m_hndl);
	SetUseLighting(TRUE);
}

//破棄
void CutInStage::Fin()
{
	if (m_hndl != -1)
	{
		MV1DeleteModel(m_hndl);
		m_hndl = -1;
	}
}
