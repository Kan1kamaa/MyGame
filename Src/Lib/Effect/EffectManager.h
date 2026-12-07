#pragma once
#include "DxLib.h"

//Effekseerのエフェクトを読み込み・再生・描画するクラス
//※Effekseer自体の初期化(Effekseer_Init)と終了(Effkseer_End)はMain.cppで行う
class EffectManager {
public:
	//エフェクトの種類
	enum EffectId {
		EFFECT_SWORDATTACK1,		//通常攻撃1
		EFFECT_SWORDATTACK2,		//通常攻撃1
		EFFECT_SWORDATTACK3,		//通常攻撃1
		EFFECT_SWORDJUMPATTACK,		//通常攻撃1
		EFFECT_SWORDSKILL,			//スキル(氷の柱)
		EFFECT_SWORDULT,			//必殺技
		EFFECT_WINDSKILL,			//風の精霊のスキル
		EFFECT_FIRESKILL,
		EFFECT_THUNDERSKILL,
		EFFECT_WATERSKILL,
		EFFECT_OVERLOAD,
		EFFECT_SHOCK,
		EFFECT_VAPORIZE,
		EFFECT_CUTIN_CHARGE,		//必殺技カットイン:剣を握ってからの溜め
		EFFECT_CUTIN_BURST,			//必殺技カットイン:決めポーズでの爆発

		EFFECT_NUM			// 全エフェクト数
	};

private:
	int m_effectHndl[EFFECT_NUM];	//ロードしたエフェクトのリソースハンドル

public:
	//コンストラクタ・デストラクタ
	EffectManager();
	~EffectManager();

	//初期化
	void Init();
	//エフェクトファイルのロード
	void Load();
	//毎フレーム更新(再生中の全エフェクトを1フレーム進める)
	void Update();
	//描画(カメラの設定が終わった後に呼ぶ)
	void Draw();
	//破棄
	void Fin();

	//エフェクトを再生する
	//@id   : 再生するエフェクト
	//@pos  : 基準となる座標(キャラクターの足元)
	//@rotY : 基準となる向き(キャラクターのY回転。エフェクトはこの方向を向いて出る)
	//@return : 再生中のエフェクトのハンドル(再生失敗は-1)
	int Play(EffectId id, const VECTOR& pos, float rotY);

	//再生中のエフェクトの位置を更新する(敵に追従させるときに毎フレーム呼ぶ)
	void SetPos(int playingHndl, EffectId id, const VECTOR& pos, float rotY);
	//そのエフェクトがまだ再生中か
	bool IsPlaying(int playingHndl);
	//再生中のエフェクトを止める
	void Stop(int playingHndl);
};
