#pragma once
#include"Scenebase.h"
#include"../Camera/CameraManager.h"
#include"../Object/Field/Sky.h"
#include "../Object/Field/Field.h"
#include"../Object/Player/CharacterManager.h"
#include"../Object/Enemy/EnemyManager.h"
#include"../Object/Enemy/Boss.h"
#include"../System/GameCollision.h"
#include"../System/SoundManager.h"
#include"../../Lib/Effect/EffectManager.h"
#include"../Object/Player/FairyManager.h"
#include"../Camera/LockOn.h"
class PlayScene : public SceneBase {
private:
	//エフェクト(Effekseer)
	EffectManager effect;
	//プレイヤー
	CharacterManager player;
	//弾
	ShotManager shot;
	//敵
	EnemyManager enemy;
	//ボス
	BossGolem boss;
	//背景
	Field field;
	Sky sky;
	//カメラ
	CameraManager camera;
	//精霊
	FairyManager fairy;
	
	LockOn lockon;

	//--- 必殺技カットインの演出 ---
	int   m_cutInChargeHndl = -1;		//再生中のcutin_chargeのハンドル(-1=再生していない)
	int   m_cutInBurstHndl = -1;		//再生中のcutin_burstのハンドル(-1=再生していない)
	bool  m_cutInBurstPlayed = false;	//今回のカットインでburstをもう再生したか
	bool  m_wasCutIn = false;			//前フレームがカットイン中だったか(終わった瞬間の検出用)
	float m_whiteRate = 0.0f;			//画面の白さ(0.0=白くない 〜 1.0=真っ白)
	float m_whiteReturnStart = 0.0f;	//カットイン終了時点の白さ(ここから白を引かせる)
	int   m_whiteReturnCnt = 0;			//カットイン終了後、白が引くまでの残りフレーム数

	//--- 必殺技の斬撃中のカメラ(高く引いた位置から見下ろす) ---
	float  m_ultCamRate = 0.0f;			//斬撃用カメラの割合(0.0=通常のカメラ 〜 1.0=斬撃用カメラ)
	VECTOR m_ultCamTarget = { 0.0f, 0.0f, 0.0f };	//斬撃用カメラの注視点(腰を少し遅れて追いかける)
	VECTOR m_ultCamDir = { 0.0f, 0.0f, 1.0f };		//斬撃用カメラを置く水平方向(注視点から見た向き。斬撃開始時に決める)
public:
	//描画
	void Draw();

private:
	//必殺技カットインの演出(エフェクトの再生・停止と、画面の白さの計算)を進める
	void UpdateUltCutIn();
	//演出をすべてやめて、最初の状態に戻す
	void ResetUltCutIn();
	//必殺技の斬撃中は、通常のカメラを高く引いたカメラで上書きする(終わったらゆっくり通常に戻す)
	void UpdateUltCamera();
	//初期化
	void Init();
	//ロード
	void Load();
	//毎フレーム計算する処理
	void Step();
	//情報更新
	void Update();
	//破棄
	void Fin();
};
