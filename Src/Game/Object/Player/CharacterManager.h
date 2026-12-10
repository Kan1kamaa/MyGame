#pragma once
#include "../ObjectBase/ObjectBase.h"
#include "../../System/Status.h"
#include "MeleeCharacter.h"

//プレイヤーが操作するキャラクターを管理するクラス
class CharacterManager : public ObjectBase {
private:
	MeleeCharacter m_char;
	//現在の上下速度(ジャンプ・重力で使用)
	float m_velocityY;
	//ノックバック時の移動
	VECTOR m_Knockbackvel;
	//前フレームのジャンプキー入力状態(押した瞬間だけジャンプさせるための判定用)
	bool m_prevKeySpace;
	//前フレームのスキル/必殺技キー入力状態(押した瞬間だけ発動させるための判定用)
	bool m_prevKeyE;
	bool m_prevKeyR;

	//HP管理
	Status m_status;
	//被弾後、無敵時間として残っているフレーム数(この間はHitCalcでダメージを受けない)
	int m_invincibleCnt;

	float m_stamina;       //現在のスタミナ
	int   m_staminaRegenWait; //消費してから回復が始まるまでの残りフレーム数
	bool m_isExhausted;	//スタミナ切れで走れない状態か
	bool m_wasDodging;	//前フレームで回避(走り出し)モーション中だったか(切り替わった瞬間の検出用)
	bool m_isDying;			//死亡中か(死亡モーション再生〜リスポーンまで。この間は操作・被弾を受け付けない)
	int  m_respawnWaitCnt;	//死亡モーションが終わってからリスポーンするまでの残りフレーム数
	bool m_hasRespawned;	//リスポーンした直後か(PlaySceneがボスをリセットするのに使う)
	
	//--- Step() から呼ぶ小さな処理(1つずつ役割を分けている) ---

	//WASD入力を読んで、カメラの向き基準の移動方向を返す
	//(長さ1にそろえてある。入力が無い/打ち消し合った時は長さ0)
	VECTOR ReadMoveDir(float cameraYaw) const;
	//移動方向と歩き/走りの区別から、このフレームの水平移動量を返す
	VECTOR CalcMoveVelocity(VECTOR moveDir, bool isRun) const;
	//攻撃の踏み込みぶんの移動量を返す(踏み込み中でなければ長さ0)
	VECTOR CalcLungeVelocity() const;
	//m_pos を移動可能範囲(フィールド)の中に収める
	void ClampInsideField();
	//移動している方向へ、m_rot.y を少しずつ回して向き直る
	void TurnToward(VECTOR moveDir);
	//ジャンプ入力と重力を処理して m_pos.y / m_velocityY を更新する
	void UpdateVertical(bool isJumpTrigger);
	//死亡中の処理(操作は受け付けず、死亡モーションが終わって少し待ったらリスポーンする)
	void StepDying();
	//スポーン地点にHP・スタミナ全回復で復活させる
	void Respawn();

public:
	//コンストラクタ・デストラクタ
	CharacterManager();
	~CharacterManager();

	//初期化
	void Init();
	//データロード
	void Load();
	//毎フレーム計算する処理
	//@cameraYaw : カメラの水平方向の向き(この向き基準でWASD移動する)
	void Step(float cameraYaw,bool isLocked,const VECTOR& targetPos);
	//毎更新
	void Update();
	//キャラクターのモデルと刀の描画(影用の描画にも使う)
	void DrawPL();
	//HP・スタミナ・操作説明・攻撃判定の球などの表示
	void DrawHUD();
	//破棄
	void Fin();

	//=========================
	//近接攻撃の当たり判定(GameCollisionから使う)
	//=========================
	//攻撃モーション中で、前方に攻撃判定を出すべきかどうか
	bool IsAttackActive() const;
	//攻撃判定(球)の中心座標。キャラの前方に置く
	VECTOR GetAttackPos() const;
	//攻撃判定(球)の半径
	float GetAttackRadius() const;

	//被弾したときの処理(無敵時間が無ければダメージを受け、HPが0になったら行動不能にする)
	void HitCalc(const ObjectBase& other) override;
	//現在操作中のキャラクターの攻撃力(近接攻撃の当たり判定で使う)
	float GetAttackPower() const override;
	//現在のHP・最大HP(HUD表示用)
	int GetHp() const { return m_status.NowHp; }
	int GetMaxHp() const { return m_status.MaxHp; }
	//リスポーンした直後ならtrueを返す(1回呼ぶとfalseに戻る)
	bool CheckRespawned();
	//攻撃・スキル・必殺技の開始時に出したいエフェクトを取り出す(PlaySceneがEffectManagerへ渡す)
	//@id : 出すエフェクト  @pos : 出す基準座標(足元)  @rotY : キャラの向き
	//@return : true = 要求あり false = 要求なし
	bool PopEffectRequest(EffectManager::EffectId& id, VECTOR& pos, float& rotY);

	//必殺技カットイン中のカメラ座標を取得する(PlaySceneがカメラに反映する)
	//@pos : カメラの位置  @target : カメラが見る位置
	//@return : true = カットイン中で取得成功  false = それ以外
	bool GetCutInCamera(VECTOR& pos, VECTOR& target)const;
	//必殺技カットインのアニメが今何フレーム目か。カットイン中でなければ-1
	float GetCutInFrame() const;
	//キャラのモデルの行列を取得する(カットイン用のマップをキャラと同じ位置・向きに置くのに使う)
	MATRIX GetModelMatrix() const;
	//剣を持っている手のボーンの座標を取得する。見つからなければfalse
	bool GetSwordPos(VECTOR& pos) const;
	//必殺技の斬撃中にカメラが追いかける位置(腰)を取得する。斬撃中でなければfalse
	bool GetUltAttackFocus(VECTOR& pos) const;
	//必殺技の斬撃(後半)のアニメが今何フレーム目か。斬撃中でなければ-1
	float GetUltFrame() const;
	//剣のボーンの行列(位置と向き)を取得する。見つからなければfalse
	bool GetSwordMatrix(MATRIX& mat) const;
};
