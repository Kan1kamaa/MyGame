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
		EFFECT_STAR_BLADE,			//必殺技の斬撃:剣にまとわせる光(剣のボーンに貼りつける)
		EFFECT_STAR_SLASH,			//必殺技の斬撃:地面の傷
		EFFECT_STAR_FINISH,			//必殺技の斬撃:とどめ(傷と同じ位置・向き)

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
	//再生中のエフェクトの新しい発生だけを止める(出ている分は自然に消えるまで残る)
	void StopRoot(int playingHndl);
	//再生中のエフェクトを、ボーンの行列(位置と向き)に貼りつける。大きさは表のscaleを使う
	void SetMatrix(int playingHndl, EffectId id, const MATRIX& boneMatrix);
	//再生中のエフェクトの再生速度を変える(1.0=そのまま、0.5=半分の速さ)
	void SetSpeed(int playingHndl, float speed);
};
