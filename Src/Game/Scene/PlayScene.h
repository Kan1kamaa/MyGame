#pragma once
#include"Scenebase.h"
#include"../Camera/CameraManager.h"
#include"../Object/Field/Sky.h"
#include "../Object/Field/Field.h"
#include "../Object/Field/CutInStage.h"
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
	CutInStage cutInStage;	//必殺技カットイン中だけ表示する背景(星空と魔法陣)

	//影(シャドウマップ)のハンドル(Init()で作成、Fin()で破棄する。-1=作っていない)
	int m_shadowHndl = -1;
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

	//--- 必殺技の斬撃中のカメラ(キャラの斜め後ろから少し見下ろす) ---
	float  m_ultCamRate = 0.0f;			//斬撃用カメラの割合(0.0=通常のカメラ 〜 1.0=斬撃用カメラ)
	VECTOR m_ultCamTarget = { 0.0f, 0.0f, 0.0f };	//斬撃用カメラの注視点(腰を少し遅れて追いかける)
	VECTOR m_ultCamDir = { 0.0f, 0.0f, 1.0f };		//斬撃用カメラを置く水平方向(注視点から見た向き。斬撃開始時に決める)

	//--- 必殺技の斬撃(後半)のエフェクト ---
	int    m_ultBladeHndl = -1;			//再生中のstar_bladeのハンドル(-1=再生していない)
	bool   m_ultSlashPlayed = false;	//今回の斬撃でstar_bladeを出して、傷の中心を決めたか
	bool   m_ultScarPlayed = false;		//今回の斬撃でstar_slash(傷)をもう出したか
	bool   m_ultFinishPlayed = false;	//今回の斬撃でstar_finishをもう出したか
	bool   m_ultImpactStarted = false;	//今回の斬撃で白飛びと揺れをもう始めたか
	bool   m_wasUlt = false;			//前フレームが斬撃中だったか(終わった瞬間の検出用)
	int    m_ultTick = 0;				//斬撃が始まってからの経過フレーム数(60fps。Effekseerのタイムラインと同じ数え方)
	VECTOR m_ultScarPos = { 0.0f, 0.0f, 0.0f };	//傷の中心(star_slashとstar_finishを出す位置)
	float  m_ultScarRotY = 0.0f;		//傷の向き(star_slashとstar_finishの向き)

	//--- 画面の白飛び(加算で色を重ねる) ---
	int   m_flashInFrames = 0;			//明るくなるまでのフレーム数
	int   m_flashOutFrames = 0;			//明るさが引くまでのフレーム数
	int   m_flashCnt = 0;				//白飛びの残りフレーム数(0=白飛びしていない)
	float m_flashRate = 0.0f;			//白飛びの強さ(0.0〜1.0)

	//--- カメラの揺れ ---
	int   m_shakeFrames = 0;			//揺れる長さ(フレーム数)
	int   m_shakeCnt = 0;				//揺れの残りフレーム数(0=揺れていない)
	float m_shakePower = 0.0f;			//揺れの大きさ(最初の1フレームでずらす最大の距離)
public:
	//描画
	void Draw();

private:
	//必殺技のカットイン中かどうか
	bool IsCutIn() const;
	//必殺技カットインの演出(エフェクトの再生・停止と、画面の白さの計算)を進める
	void UpdateUltCutIn();
	//演出をすべてやめて、最初の状態に戻す
	void ResetUltCutIn();
	//必殺技の斬撃中は、通常のカメラを斜め後ろからのカメラで上書きする(終わったらゆっくり通常に戻す)
	void UpdateUltCamera();
	//必殺技の斬撃(後半)のエフェクトを、アニメのフレームに合わせて出す・止める
	void UpdateUltSlash();
	//斬撃のエフェクトをすべてやめて、最初の状態に戻す
	void ResetUltSlash();
	//画面の白飛びを始める
	//@inFrames : 明るくなるまでのフレーム数  @outFrames : 明るさが引くまでのフレーム数
	void StartScreenFlash(int inFrames, int outFrames);
	//カメラの揺れを始める
	//@frames : 揺れる長さ(フレーム数)  @power : 揺れの大きさ(だんだん小さくなる)
	void StartShake(int frames, float power);
	//白飛びを1フレーム進める
	void UpdateScreenFlash();
	//カメラの揺れを1フレーム進める(カメラの設定がすべて終わった後に呼ぶ)
	void UpdateShake();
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
