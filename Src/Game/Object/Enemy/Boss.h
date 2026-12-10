#pragma once
#include"../Enemy/EnemyBase.h"
#include"../../System/Status.h"

class BossGolem : public EnemyBase {
private:
	int m_attackCoolCnt;	//次の攻撃を出すまでのフレーム数
	int m_JumpatackCoolCnt;//ジャンプ攻撃のクールダウン
	int m_RockPillarCoolCnt;//ロックピラー攻撃のクールダウン
	//被弾後、無敵時間として残っているフレーム数(この間はHitCalcでダメージを受けない)
	int m_invincibleCnt;
	//現在の上下速度(ジャンプ・重力で使用)
	float m_velocityY;
	bool m_IsGround; //地面に足がついているか
	bool m_isJumping;		//ジャンプ攻撃で空中にいるか
	VECTOR m_jumpTarget;	//ジャンプ攻撃の着地目標(踏み切った瞬間のプレイヤー位置)
	VECTOR m_jumpMove;		//ジャンプ攻撃中の1フレームあたりの水平移動量(踏み切った瞬間に固定)
	int m_landingHitCnt;	//ジャンプ攻撃の着地の衝撃判定を出している残りフレーム数
	int m_stunCnt;			//感電で硬直している残りフレーム数
	
	enum EnemyState
	{
		Search,
		Chase,
		Attack,
		JumpAttack,
		RockPillar,
		Down,
		Stunned,	//感電で硬直中

	};
	EnemyState m_state;	//現在の行動状態

	//BossGolemモデルに書き出されているアニメーションの並び順
	enum AnimID
	{
		ANIM_ATTACK1,
		ANIM_ATTACK2,
		ANIM_ATTACK3,
		ANIM_DEATH,
		ANIM_DOWN,
		ANIM_IDLE,
		ANIM_JUMPATTACK,
		ANIM_ROCKPILLAR,
		ANIM_ROLLINGATTACK,
		ANIM_THROWROCK,
		ANIM_WALK,
	};



	//moveDirの方向へ少しずつ向き直る
	void TurnToward(const VECTOR& moveDir);
	//プレイヤーが索敵範囲外にいるときはその場で待機する
	void StepSearch();
	//プレイヤーを追いかける
	void StepChase(const VECTOR& playerPos);
	//プレイヤーを攻撃する
	void StepAttack(const VECTOR& playerPos);
	//ジャンプ攻撃でプレイヤーを攻撃する
	void StepJumpAttack(const VECTOR& playerPos);
	//地面から棘を出して攻撃する
	void StepRockPillar(const VECTOR& playerPos);
public:
	//コンストラクタ・デストラクタ
	BossGolem();
	~BossGolem();

	//初期化
	void Init();
	//ロード
	void Load();
	//毎フレーム計算する処理
	//@playerPos : プレイヤーの現在座標(索敵・追跡・攻撃の判定に使う)
	void Step(const VECTOR& playerPos);
	//描画(被弾直後は赤く光らせる)
	void Draw();
	//モデルだけを描く(影用の描画で使う。HPの文字などは描かない)
	void DrawModelOnly();
	//出現させる
	//@pos : 出現させる座標
	//@return : true = 成功  false = 失敗(既に出現中)


	bool Request(const VECTOR& pos);
	//出現中・倒された後に関係なく、状態を初期に戻して指定座標に出し直す(プレイヤーのリスポーン時に使う)
	//@pos : 出現させる座標
	void Reset(const VECTOR& pos);

	void HitCalc(const ObjectBase& other);

	float GetAttackPower()const { return m_status.AttackPower; };
	//攻撃判定を出しているか(攻撃モーションの振り下ろし区間・ジャンプ攻撃の着地直後だけtrue)
	bool IsAttackActive() const override;
	//攻撃判定(球)の中心座標。通常攻撃はボスの前方、ジャンプ攻撃の着地は足元
	VECTOR GetAttackPos() const override;
	//攻撃判定(球)の半径
	float GetAttackRadius() const override;
	//現在のHP・最大HP(HUD表示用)
	int GetBossHp() const { return m_status.NowHp; }
	int GetBossMaxHp() const { return m_status.MaxHp; }

	void OnDead()override;

	//感電で硬直しているか
	bool IsStunned()const override;
};
