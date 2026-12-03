#include "ActorBase.h"

//アニメーションのタイプ
enum tagAnimState
{
	ANIMSTATE_NORMAL,	//通常再生　最後に停止
	ANIMSTATE_LOOP,		//ループ再生
};

//アニメを切り替えるとき、前のアニメと混ぜるフレーム数(大きいほどゆっくり切り替わる)
static const float BLEND_FRAME = 6.0f;

//コンストラクタ
//アタッチIDは0も有効な番号なので、「無し」は-1にしておく
ActorBase::ActorBase() : m_animData{ 0.0f,0.0f,0.0f,-1,-1,0,-1,1.0f }
{

}

//デストラクタ
ActorBase::~ActorBase()
{
	Fin();
}

//初期化処理
void ActorBase::Init()
{
	ObjectBase::Init();
	m_animData = { 0.0f,0.0f,0.0f,-1,-1,0,-1,1.0f };
}

//アニメーション再生(最終フレームで停止)
void ActorBase::RequestAnim(int index, float animSpeed, int animSrcHndl, bool isCheck)
{
	//同じアニメがすでに再生中なら何もしない(最初から再生し直さない)
	if (index == m_animData.m_index)
	{
		return;
	}
	//ブレンドの途中で次の切り替えが来たら、一番古いアニメはここで外す
	DetachPrevAnim();

	//今のアニメは外さずに「前のアニメ」にする(切り替えた瞬間の姿勢で止まる)
	m_animData.m_prevAttachID = m_animData.m_attachID;

	//アニメーション再生処理と各種データセット
	m_animData.m_attachID = MV1AttachAnim(m_hndl, index, animSrcHndl, isCheck);

	if (m_animData.m_prevAttachID != -1 && m_animData.m_attachID != -1)
	{
		//混ぜる相手がいるので、今のアニメは0%から始める
		m_animData.m_blendRate = 0.0f;
	}
	else
	{
		//最初のアニメや、アタッチに失敗したときは混ぜない
		DetachPrevAnim();
		m_animData.m_blendRate = 1.0f;
	}
	ApplyBlendRate();

	m_animData.m_index = index;

	m_animData.m_nowFrm = 0.0f;

	m_animData.m_endFrm = MV1GetAnimTotalTime(m_hndl, m_animData.m_index);

	m_animData.m_speed = animSpeed;

	m_animData.m_state = ANIMSTATE_NORMAL;

}

//アニメーションループ再生
void ActorBase::RequestLoopAnim(int index, float animSpeed, int animSrcHndl, bool isCheck)
{
	RequestAnim(index, animSpeed, animSrcHndl, isCheck);
	m_animData.m_state = ANIMSTATE_LOOP;
}

//前のアニメと混ぜずに切り替える
void ActorBase::RequestAnimNoBlend(int index, float animSpeed)
{
	RequestAnim(index, animSpeed);

	//前のアニメはすぐ外して、今のアニメを100%にする
	DetachPrevAnim();
	m_animData.m_blendRate = 1.0f;
	ApplyBlendRate();
}

//安全にアニメをデタッチ(今のアニメと前のアニメの両方)
void ActorBase::DetachAnim()
{
	DetachPrevAnim();

	if (m_animData.m_attachID != -1)
	{
		MV1DetachAnim(m_hndl, m_animData.m_attachID);
		m_animData.m_attachID = -1;
	}
}

//ブレンド中の「前のアニメ」だけをデタッチ
void ActorBase::DetachPrevAnim()
{
	if (m_animData.m_prevAttachID != -1)
	{
		MV1DetachAnim(m_hndl, m_animData.m_prevAttachID);
		m_animData.m_prevAttachID = -1;
	}
}

//今のアニメと前のアニメに、割合を設定する(2つの合計は必ず1.0)
void ActorBase::ApplyBlendRate()
{
	if (m_animData.m_attachID != -1)
	{
		MV1SetAttachAnimBlendRate(m_hndl, m_animData.m_attachID, m_animData.m_blendRate);
	}
	if (m_animData.m_prevAttachID != -1)
	{
		MV1SetAttachAnimBlendRate(m_hndl, m_animData.m_prevAttachID, 1.0f - m_animData.m_blendRate);
	}
}

//更新処理
void ActorBase::Update()
{
	ObjectBase::Update();
	//アニメーションしてなかったら終了
	if (m_animData.m_attachID == -1)
	{
		return;
	}

	//ブレンド中なら、今のアニメの割合を少しずつ増やす
	if (m_animData.m_prevAttachID != -1)
	{
		m_animData.m_blendRate += 1.0f / BLEND_FRAME;

		if (m_animData.m_blendRate >= 1.0f)
		{
			//切り替え終わったので、前のアニメを外す
			m_animData.m_blendRate = 1.0f;
			DetachPrevAnim();
		}
		ApplyBlendRate();
	}

	//アニメ時間更新
	m_animData.m_nowFrm += m_animData.m_speed;

	//最後まできたら状況に合わせて動作を変える
	if (m_animData.m_nowFrm >= m_animData.m_endFrm)
	{
		switch (m_animData.m_state)
		{
		case ANIMSTATE_NORMAL:
			//最終フレームで停止
			m_animData.m_nowFrm = m_animData.m_endFrm;
			break;

		case ANIMSTATE_LOOP:
			//最初のフレームに戻る
			m_animData.m_nowFrm = 0.0f;
			break;
		}
	}
	//アニメ時間を設定
	MV1SetAttachAnimTime(m_hndl, m_animData.m_attachID, m_animData.m_nowFrm);
}
