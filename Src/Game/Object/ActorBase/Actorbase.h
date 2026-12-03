#pragma once
#include "../ObjectBase/ObjectBase.h"

//アニメーションする物体の基底クラス
class ActorBase : public ObjectBase
{
protected:
	typedef struct
	{
		float m_nowFrm;		//現在のアニメ再生時間
		float m_endFrm;		//アニメの終了時間
		float m_speed;		//アニメーションの速度
		int	  m_attachID;	//アタッチID
		int   m_index;		//再生中のアニメID
		int   m_state;		//アニメの状態(ループor再生後停止)
		int   m_prevAttachID;	//ブレンド中の「前のアニメ」のアタッチID(無ければ-1)
		float m_blendRate;		//「今のアニメ」の割合(0.0～1.0。1.0でブレンド終了)
	}ANIM_DATA;

	ANIM_DATA m_animData;	//アニメーションデータ 一式

public:
	//コンストラクタ・デストラクタ
	ActorBase();
	virtual ~ActorBase();

	//初期化処理
	virtual void Init();

	//情報更新
	virtual void Update();

	//=========================
	//アニメーション関連
	//=========================
	//アニメーション再生（最終フレームで停止）
	//@index       : アタッチするアニメ番号
	//@animSpeed   : アニメ再生速度
	//@animSrcHndl : 別モデルのアニメを使う場合の元ハンドル
	//@isCheck	   : 別モデルのアニメを使う場合にフレーム名チェックするか

	void RequestAnim(int index, float animSpeed, int animSrcHndl = -1, bool isCheck = false);

	void RequestLoopAnim(int index, float animSpeed, int animSrcHndl = -1, bool isCheck = false);

	//アニメーション再生(前のアニメと混ぜずに一瞬で切り替える。カメラが切り替わる場面用)
	void RequestAnimNoBlend(int index, float animSpeed);

	//デバッグ用:現在再生中のアニメ番号とアタッチ結果(-1ならアタッチ失敗)
	int GetAnimIndex() const { return m_animData.m_index; }
	int GetAnimAttachID() const { return m_animData.m_attachID; }

private:
	//安全にアニメをデタッチ(今のアニメと前のアニメの両方)
	void DetachAnim();

	//ブレンド中の「前のアニメ」だけをデタッチ
	void DetachPrevAnim();

	//今のアニメと前のアニメに、割合を設定する
	void ApplyBlendRate();
};
