#include "EffectManager.h"
#include "EffekseerForDXLib.h"
#include <math.h>

namespace {
	//エフェクト1種類ぶんの設定
	struct EffectInfo {
		const char* path;		//エフェクトファイルのパス
		float forwardDist;		//基準座標から向いている方向へずらす距離
		float height;			//基準座標から上へずらす高さ
		float scale;			//拡大率(Effekseerの1単位を、このゲームの大きさに合わせる)
		float rotOffsetY;		//向きの補正(エフェクトの正面とキャラの正面がずれているとき用)
	};

	//EffectId と同じ並びで書くこと
	const EffectInfo EFFECT_INFO[EffectManager::EFFECT_NUM] = {
		{ "Data/Effect/SwordAttack/SwordAttack1.efkefc", 12.0f, 10.0f, 4.0f, DX_PI_F },	
		{ "Data/Effect/SwordAttack/SwordAttack2.efkefc", 12.0f, 10.0f, 4.0f, DX_PI_F },
		{ "Data/Effect/SwordAttack/SwordAttack3.efkefc", 12.0f, 10.0f, 4.0f, DX_PI_F },
		{ "Data/Effect/SwordAttack/SwordJumpAttack.efkefc", 5.0f, -20.0f, 4.0f, DX_PI_F },
		{ "Data/Effect/SwordSkill/SwordSkill.efkefc",   30.0f,  0.0f, 5.0f, DX_PI_F },
		{ "Data/Effect/SwordUlt/SwordUlt.efkefc",        0.0f,  0.0f, 5.0f, 1.5 },	
		{"Data/Effect/WindSkill/WindSkill.efkefc",0.0f,0.1f,5.0f,0.0f},
		{"Data/Effect/FireSkill/FireSkill2.efkefc",0.0f,0.1f,5.0f,0.0f},
		{"Data/Effect/ThunderSkill/ThunderSkill2.efkefc",-7.0f,0.1f,10.0f,0.0f},
		{"Data/Effect/WaterSkill/WaterSkill.efkefc",0.0f,0.1f,10.0f,0.0f},
		{"Data/Effect/Overload/Overload.efkefc",0.0f,0.1f,10.0f,0.0f},
		{"Data/Effect/Shock/Shock.efkefc",0.0f,0.0f,20.0f,0.0f},
		{"Data/Effect/Vaporize/Vaporize.efkefc",0.0f,-10.0f,30.0f,0.0f},
		{"Data/Effect/SwordCutIn/cutin_charge.efkefc",0.0f,0.0f,20.0f,0.0f},	//EFFECT_CUTIN_CHARGE(剣のボーンの位置に出す)
		{"Data/Effect/SwordCutIn/cutin_burst.efkefc",-10.0f,20.0f,25.0f,0.0f},	//EFFECT_CUTIN_BURST(足元から10上げて胸の高さに出す。決めポーズのカメラは胸から上を映すため)
		{"Data/Effect/StarSlash/star_blade.efkefc",0.0f,0.0f,8.0f,0.0f},	//EFFECT_STAR_BLADE(剣のボーンに貼りつける)
		{"Data/Effect/StarSlash/star_slash.efkefc",0.0f,0.0f,15.0f,0.0f},	//EFFECT_STAR_SLASH(傷の中心はPlaySceneで計算して渡す)
		{"Data/Effect/StarSlash/star_finish.efkefc",0.0f,0.0f,15.0f,0.0f},	//EFFECT_STAR_FINISH(star_slashと同じ位置・向き)

	};
}

//コンストラクタ
EffectManager::EffectManager()
{
	for (int i = 0; i < EFFECT_NUM; i++)
	{
		m_effectHndl[i] = -1;
	}
}

//デストラクタ
EffectManager::~EffectManager()
{
	Fin();
}

//初期化
void EffectManager::Init()
{
	for (int i = 0; i < EFFECT_NUM; i++)
	{
		m_effectHndl[i] = -1;
	}
}

//エフェクトファイルのロード
void EffectManager::Load()
{
	for (int i = 0; i < EFFECT_NUM; i++)
	{
		if (m_effectHndl[i] == -1)
		{
			m_effectHndl[i] = LoadEffekseerEffect(EFFECT_INFO[i].path);
		}
	}
}

//毎フレーム更新
void EffectManager::Update()
{
	UpdateEffekseer3D();
}

//描画
void EffectManager::Draw()
{
	//DXライブラリのカメラ設定をEffekseerへ反映してから描画する
	Effekseer_Sync3DSetting();
	DrawEffekseer3D();
}

//破棄
void EffectManager::Fin()
{
	for (int i = 0; i < EFFECT_NUM; i++)
	{
		if (m_effectHndl[i] != -1)
		{
			DeleteEffekseerEffect(m_effectHndl[i]);
			m_effectHndl[i] = -1;
		}
	}
}

//エフェクトを再生する
int EffectManager::Play(EffectId id, const VECTOR& pos, float rotY)
{
	if (id < 0 || id >= EFFECT_NUM)
	{
		return -1;
	}
	if (m_effectHndl[id] == -1)
	{
		return -1;
	}

	const EffectInfo& info = EFFECT_INFO[id];

	//キャラの向いている方向(CharacterManagerの前方ベクトルと同じ取り方)へずらした位置に出す
	VECTOR forward = { -sinf(rotY), 0.0f, -cosf(rotY) };
	VECTOR playPos = VAdd(pos, VScale(forward, info.forwardDist));
	playPos.y += info.height;

	int playingHndl = PlayEffekseer3DEffect(m_effectHndl[id]);
	if (playingHndl == -1)
	{
		return -1;
	}
	SetPosPlayingEffekseer3DEffect(playingHndl, playPos.x, playPos.y, playPos.z);
	SetRotationPlayingEffekseer3DEffect(playingHndl, 0.0f, rotY + info.rotOffsetY, 0.0f);
	SetScalePlayingEffekseer3DEffect(playingHndl, info.scale, info.scale, info.scale);
	return playingHndl;
}

void EffectManager::SetPos(int playingHndl, EffectId id, const VECTOR& pos, float rotY)
{
	if (playingHndl == -1 || id >= EFFECT_NUM)
	{
		return;
	}
	const EffectInfo& info = EFFECT_INFO[id];
	//キャラの向いている方向(CharacterManagerの前方ベクトルと同じ取り方)へずらした位置に出す
	VECTOR forward = { -sinf(rotY), 0.0f, -cosf(rotY) };
	VECTOR playPos = VAdd(pos, VScale(forward, info.forwardDist));
	playPos.y += info.height;
	SetPosPlayingEffekseer3DEffect(playingHndl, playPos.x, playPos.y, playPos.z);
}

bool EffectManager::IsPlaying(int playingHndl)
{
	if (playingHndl == -1)
	{
		return false;
	}
	if (IsEffekseer3DEffectPlaying(playingHndl) == 0)
	{
		return true;
	}
	return false;
}

void EffectManager::Stop(int playingHndl)
{
	if (playingHndl == -1)
	{
		return;
	}
	StopEffekseer3DEffect(playingHndl);
}
//再生中のエフェクトの新しい発生だけを止める(出ている分は自然に消えるまで残る)
void EffectManager::StopRoot(int playingHndl)
{
	if (playingHndl == -1)
	{
		return;
	}
	GetEffekseer3DManager()->StopRoot(playingHndl);
}

//再生中のエフェクトの再生速度を変える
void EffectManager::SetSpeed(int playingHndl, float speed)
{
	if (playingHndl == -1)
	{
		return;
	}
	SetSpeedPlayingEffekseer3DEffect(playingHndl, speed);
}

//再生中のエフェクトを、ボーンの行列(位置と向き)に貼りつける
void EffectManager::SetMatrix(int playingHndl, EffectId id, const MATRIX& boneMatrix)
{
	if (playingHndl == -1 || id < 0 || id >= EFFECT_NUM)
	{
		return;
	}
	const EffectInfo& info = EFFECT_INFO[id];

	//ボーンの行列から向きの軸(X・Y・Z)を取り出す。モデルの拡大率が混ざっているので、長さを1にそろえる
	VECTOR axisX = VNorm(VGet(boneMatrix.m[0][0], boneMatrix.m[0][1], boneMatrix.m[0][2]));
	VECTOR axisY = VNorm(VGet(boneMatrix.m[1][0], boneMatrix.m[1][1], boneMatrix.m[1][2]));
	VECTOR axisZ = VNorm(VGet(boneMatrix.m[2][0], boneMatrix.m[2][1], boneMatrix.m[2][2]));

	//向きの軸に表の大きさを掛け、位置はボーンの位置そのままにして、Effekseerの行列にする
	Effekseer::Matrix43 mat;
	mat.Value[0][0] = axisX.x * info.scale;
	mat.Value[0][1] = axisX.y * info.scale;
	mat.Value[0][2] = axisX.z * info.scale;
	mat.Value[1][0] = axisY.x * info.scale;
	mat.Value[1][1] = axisY.y * info.scale;
	mat.Value[1][2] = axisY.z * info.scale;
	mat.Value[2][0] = axisZ.x * info.scale;
	mat.Value[2][1] = axisZ.y * info.scale;
	mat.Value[2][2] = axisZ.z * info.scale;
	mat.Value[3][0] = boneMatrix.m[3][0];
	mat.Value[3][1] = boneMatrix.m[3][1];
	mat.Value[3][2] = boneMatrix.m[3][2];
	GetEffekseer3DManager()->SetMatrix(playingHndl, mat);
}
