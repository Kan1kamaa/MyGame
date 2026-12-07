#pragma once
#include "../ActorBase/ActorBase.h"
#include "../../../Lib/Effect/EffectManager.h"

//近接攻撃キャラクター(操作キャラクター)
class MeleeCharacter : public ActorBase {
private:
	int  m_effectRequest;   //モーション開始時に出したいエフェクト(EffectManager::EffectId。無ければ-1)

	int  m_comboStage;      //現在のコンボ段階(0=攻撃していない、1〜3=攻撃中の段)
	bool m_attackStarted;
	bool m_prevAttackInput; //前フレームの攻撃キー入力状態(トリガー判定用)
	bool m_comboQueued;     //次の段への攻撃入力を予約しているか(モーション終盤でつなげる)

	int m_weaponHndl;      //刀のモデルハンドル(左手用)
	int m_weaponHndl2;     //刀のモデルハンドル(右手用。ジャンプ攻撃の両手持ちでのみ使う)
	int m_handFrameIndexL; //左手のボーン(フレーム)番号。見つからなければ-1
	int m_handFrameIndexR; //右手のボーン(フレーム)番号。見つからなければ-1
	int m_camPosIndex;     //カットイン用カメラ位置のボーン(フレーム)番号。見つからなければ負の値
	int m_camTargetIndex;  //カットイン用カメラ注視点のボーン(フレーム)番号。見つからなければ負の値
	//指定した段の攻撃モーションを開始する
	void StartAttack(int stage);
	//ジャンプ開始モーションを再生する
	void StartJump();
	//空中攻撃モーションを再生する。velocityYに上向きの速度を入れて、最後まで空中で出し切れるようにする
	void StartJumpAttack(float& velocityY);
	//スキルモーションを再生する
	void StartSkill();
	//必殺技を開始する(カットインから再生)
	void StartUlt();
	//必殺技の後半(斬撃)を開始する
	void StartUltAttack();
	//被弾モーションを再生する
	void StartDamege();
	//被弾モーション大を再生する
	void StartDamege2();
	//地上の通常攻撃(1〜3段目)モーションを再生中かどうか
	bool IsGroundAttackMotion() const;
	//攻撃モーション(地上1〜3段目、空中攻撃)を再生中かどうか。刀を持たせるかどうかの判定にも使う
	bool IsAttackMotion() const;

public:
	MeleeCharacter();

	//初期化
	void Init() override;
	//データロード
	void Load();
	//終了処理(刀のモデルの後片付けも行う)
	void Fin();

	void UpdateAnimState(bool isAttackInput, bool isMoveInput, bool isRunInput,
		bool isGrounded, float& velocityY, bool isJumpTrigger,
		bool isSkillTrigger, bool isUltTrigger);
	void ResetToIdle();
	bool IsAttacking() const;
	bool IsAttackActive() const;
	//必殺技のカットイン中かどうか
	bool IsUltCutIn() const;
	//必殺技中(カットインと斬撃の両方)かどうか。この間は無敵にする
	bool IsUsingUlt() const;
	//走り出し(=回避)モーション中かどうか。この間は無敵にする
	bool IsDodging() const;
	bool IsDamageMotion()const;
	bool IsDamage2Motion()const;
	bool IsDeathMotion()const;
	//死亡モーションを最後まで再生し終えたか(リスポーンのタイミング判定に使う)
	bool IsDeathFinished()const;
	//死亡モーションを再生する(CharacterManagerから呼ぶのでpublic)
	void StartDeath();
	//被弾ダメージが大きいか
	void OnDamage(bool isBig);
	float GetLungeSpeed() const;
	void UpdateWeapon();
	void DrawWeapon();
	int GetWeaponFrameIndex() const { return m_handFrameIndexL; }
	int GetWeaponFrameIndexR() const { return m_handFrameIndexR; }

	//カットイン中のカメラの位置と注視点を取得する。カットイン中でなければfalse
	bool GetCutInCamera(VECTOR& pos, VECTOR& target)const;
	//カットインのアニメが今何フレーム目か。カットイン中でなければ-1
	float GetCutInFrame() const;
	//剣を持っている手(右手)のボーンの座標を取得する。見つからなければfalse
	bool GetSwordPos(VECTOR& pos) const;

	float GetAttackPower() const override;

	//モーション開始時に出したいエフェクトを取り出す(取り出すと要求は消える)
	//@return : true = 要求あり(idに種類が入る) false = 要求なし
	bool PopEffectRequest(EffectManager::EffectId& id);

	bool PopAttackStart();
};
