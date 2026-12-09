#include"PlayScene.h"

//ボスの出現座標(プレイヤーのスポーン地点から少し離れた場所)
static const VECTOR BOSS_SPAWN_POS = { 0.0f, 0.0f, 300.0f };

//必殺技カットインの演出タイミング(カットインのアニメの何フレーム目か)
//(Ult_CutInは0〜120フレーム。歩き0〜30、手31〜60、顔61〜92、決めポーズ93〜120)
static const float CUTIN_CHARGE_START = 54.0f;		//手が剣を握った瞬間:cutin_chargeを再生(剣のボーンに追従させる)
static const float CUTIN_WHITE_OUT_START = 88.0f;	//ホワイトアウト開始:cutin_chargeを止めて画面を白くしていく
static const float CUTIN_WHITE_FULL = 93.0f;		//真っ白:決めポーズのカメラに切り替わる。同じフレームでcutin_burstを再生
static const float CUTIN_WHITE_IN_END = 99.0f;		//白が引ききる
static const float CUTIN_WHITE2_START = 112.0f;		//2回目のホワイトアウト開始
static const float CUTIN_WHITE2_FULL = 120.0f;		//真っ白:cutin_burstを止める(ゲームに戻る)
static const int   CUTIN_RETURN_FRAMES = 12;		//カットイン終了後、ゲーム画面で白が引くまでのフレーム数

//必殺技の斬撃中のカメラ(参考動画のように、高い位置から引いて全体を見せる)
static const float ULT_CAM_DISTANCE = 120.0f;		//注視点からカメラまでの距離(通常のカメラは50)
static const float ULT_CAM_PITCH = 0.85f;			//見下ろす角度(ラジアン。約50度)
static const float ULT_CAM_FOLLOW = 0.15f;			//注視点が腰を追いかける速さ(1.0で遅れなし)
static const int   ULT_CAM_RETURN_FRAMES = 30;		//斬撃が終わってから通常のカメラに戻るまでのフレーム数

//カットインのフレーム数から、画面の白さ(0.0〜1.0)を求める
static float CalcCutInWhite(float frame)
{
	//1回目のホワイトアウト:だんだん白くなる
	if (frame < CUTIN_WHITE_OUT_START)
	{
		return 0.0f;
	}
	if (frame < CUTIN_WHITE_FULL)
	{
		return (frame - CUTIN_WHITE_OUT_START) / (CUTIN_WHITE_FULL - CUTIN_WHITE_OUT_START);
	}
	//真っ白から、だんだん元の画面に戻る
	if (frame < CUTIN_WHITE_IN_END)
	{
		return 1.0f - (frame - CUTIN_WHITE_FULL) / (CUTIN_WHITE_IN_END - CUTIN_WHITE_FULL);
	}
	if (frame < CUTIN_WHITE2_START)
	{
		return 0.0f;
	}
	//2回目のホワイトアウト:だんだん白くなって、真っ白のままゲームに戻る
	if (frame < CUTIN_WHITE2_FULL)
	{
		return (frame - CUTIN_WHITE2_START) / (CUTIN_WHITE2_FULL - CUTIN_WHITE2_START);
	}
	return 1.0f;
}


// 描画処理
void PlayScene::Draw()
{
	//必殺技のカットイン中は、HUDやロックオンの印を出さない(演出の邪魔になるため)
	bool isCutIn = false;
	if (player.GetCutInFrame() >= 0.0f)
	{
		isCutIn = true;
	}

	field.Draw();
	sky.Draw();
	player.DrawPL();
	fairy.Draw();
	if (isCutIn == false)
	{
		player.DrawHUD();
	}
	shot.Draw();
	camera.Draw();
	enemy.Draw();
	boss.Draw();
	//GameCollision::DrawExplosionDebug();	//爆発の範囲の表示(デバッグ用)
	effect.Draw();
	if (isCutIn == false)
	{
		lockon.Draw();
	}

	//必殺技カットインのホワイトアウト(HUDも含めて、一番手前に白を重ねる)
	if (m_whiteRate > 0.0f)
	{
		int screenW = 0;
		int screenH = 0;
		GetDrawScreenSize(&screenW, &screenH);
		SetDrawBlendMode(DX_BLENDMODE_ALPHA, (int)(255.0f * m_whiteRate));
		DrawBox(0, 0, screenW, screenH, GetColor(255, 255, 255), TRUE);
		SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
	}
}

//初期化
void PlayScene::Init()
{
	field.Init();
	sky.Init();
	player.Init();
	fairy.Init();
	camera.Init();
	shot.Init();
	enemy.Init();
	boss.Init();
	effect.Init();
	lockon.Init();
	ResetUltCutIn();
	m_state = LOAD;
}

//ロード
void PlayScene::Load()
{
	field.Load();
	sky.Load();
	enemy.Load();
	boss.Load();
	player.Load();
	fairy.Load();
	shot.Load();
	effect.Load();
	boss.Request(BOSS_SPAWN_POS);
	Step();
	Update();
	//BGMは一旦オフ
	//SoundManager::Play(SoundManager::GAME_BGM, DX_PLAYTYPE_LOOP);
	m_state = START;
}

//毎フレーム計算する処理
void PlayScene::Step()
{
	if (camera.GetCameraID() == 0)
	{
		//先にマウスでカメラを回し、移動がこのフレームのカメラ向きを使うようにする
		if (lockon.IsLocked() == true)
		{
			camera.UpdateLockOn(player.GetPos(), lockon.GetTargetPos());
		}
		else
		{
			camera.UpdateLook();
		}
		player.Step(camera.GetYaw(), lockon.IsLocked(), lockon.GetTargetPos());
		fairy.Step(player.GetPos(),player.GetRot().y,lockon.IsLocked(), lockon.GetTargetPos());
		shot.Step();
		enemy.Step(player.GetPos());
		boss.Step(player.GetPos());
		sky.Step();
		lockon.Step(enemy, boss, player.GetPos(), camera.GetYaw());
		//攻撃・スキル・必殺技が始まったらエフェクトを出す
		EffectManager::EffectId effectId;
		VECTOR effectPos;
		float effectRotY;
		if (player.PopEffectRequest(effectId, effectPos, effectRotY) == true)
		{
			effect.Play(effectId, effectPos, effectRotY);
		}
		if (fairy.PopEffectRequest(effectId, effectPos, effectRotY) == true)
		{
			effect.Play(effectId, effectPos, effectRotY);
		}
	}
	//カメラの更新
	camera.Step(player.GetPos());
	//各種当たり判定
	GameCollision::CheckHitEnemyToShot(enemy, shot);
	GameCollision::CheckHitEnemyAttackToPlayer(enemy, player);
	GameCollision::CheckHitPlayerAttackToEnemy(player, enemy);
	GameCollision::CheckHitBossToShot(boss, shot);
	GameCollision::CheckHitBossAttackToPlayer(boss, player);
	GameCollision::CheckHitPlayerAttackToBoss(player, boss);
	GameCollision::CheckHitFairySkillToEnemy(fairy, enemy, effect);
	GameCollision::CheckHitFairySkillToBoss(fairy, boss, effect);
	//スキルの判定で記録された爆発(過負荷)を処理する
	GameCollision::ProcessExplosion(enemy, boss,effect);
	GameCollision::ProcessShockEffectManager(enemy, boss, effect);

	//プレイヤーがリスポーンしたら、ボスも最初の状態に戻して出し直す
	if (player.CheckRespawned() == true)
	{
		boss.Reset(BOSS_SPAWN_POS);
		fairy.Reset();
		lockon.Init();
	}
}

// 更新処理
void PlayScene::Update()
{
	field.Update();
	sky.Update(player.GetPos());
	player.Update();
	fairy.Update();
	shot.Update();
	enemy.Update();
	boss.Update();
	camera.Update();
	//必殺技のカットイン中は、通常のカメラ設定をモーション側のカメラで上書きする
	//(player.Update()でアニメが進んだ後、かつcamera.Update()の後に行うこと)
	VECTOR cutPos, cutTarget;
	if (player.GetCutInCamera(cutPos, cutTarget) == true)
	{
		SetCameraPositionAndTarget_UpVecY(cutPos, cutTarget);
	}
	//斬撃中は高く引いたカメラにする
	UpdateUltCamera();
	//カットイン中のエフェクトと白さを進める(手のボーンの位置はplayer.Update()の後に読む)
	UpdateUltCutIn();
	effect.Update();
}

//必殺技の斬撃中のカメラ
//通常のカメラ(camera.Update()で設定済み)の位置・注視点と、斬撃用カメラの位置・注視点を割合で混ぜて設定する
void PlayScene::UpdateUltCamera()
{
	VECTOR normalPos = GetCameraPosition();
	VECTOR normalTarget = GetCameraTarget();

	VECTOR focus;
	if (player.GetUltAttackFocus(focus) == true)
	{
		if (m_ultCamRate <= 0.0f)
		{
			//斬撃の始まり:カットイン明けの白で隠れているので、すぐに斬撃用カメラにする
			//カメラを置く向きは、今の通常カメラの水平方向を使う(途中でマウスを動かしても回らないよう固定)
			VECTOR dir = VSub(normalPos, normalTarget);
			dir.y = 0.0f;
			if (VSize(dir) > 0.001f)
			{
				m_ultCamDir = VNorm(dir);
			}
			m_ultCamTarget = focus;
		}
		m_ultCamRate = 1.0f;
		//注視点は腰を少し遅れて追いかける(ジャンプや急降下でカメラががくがくしないように)
		m_ultCamTarget = VAdd(m_ultCamTarget, VScale(VSub(focus, m_ultCamTarget), ULT_CAM_FOLLOW));
	}
	else if (m_ultCamRate > 0.0f)
	{
		//斬撃が終わったら、だんだん通常のカメラに戻す
		m_ultCamRate -= 1.0f / (float)ULT_CAM_RETURN_FRAMES;
		if (m_ultCamRate < 0.0f)
		{
			m_ultCamRate = 0.0f;
		}
	}

	if (m_ultCamRate <= 0.0f)
	{
		return;
	}

	//斬撃用カメラの位置:注視点から、決めた水平方向へ引いて、上に持ち上げる
	VECTOR offset = VScale(m_ultCamDir, cosf(ULT_CAM_PITCH) * ULT_CAM_DISTANCE);
	offset.y = sinf(ULT_CAM_PITCH) * ULT_CAM_DISTANCE;
	VECTOR ultPos = VAdd(m_ultCamTarget, offset);

	//なめらかに混ぜる(始めと終わりをゆっくりにする)
	float t = m_ultCamRate * m_ultCamRate * (3.0f - 2.0f * m_ultCamRate);
	VECTOR pos = VAdd(normalPos, VScale(VSub(ultPos, normalPos), t));
	VECTOR target = VAdd(normalTarget, VScale(VSub(m_ultCamTarget, normalTarget), t));
	SetCameraPositionAndTarget_UpVecY(pos, target);
}

//演出をすべてやめて、最初の状態に戻す
void PlayScene::ResetUltCutIn()
{
	effect.Stop(m_cutInChargeHndl);
	effect.Stop(m_cutInBurstHndl);
	m_cutInChargeHndl = -1;
	m_cutInBurstHndl = -1;
	m_cutInBurstPlayed = false;
	m_wasCutIn = false;
	m_whiteRate = 0.0f;
	m_whiteReturnStart = 0.0f;
	m_whiteReturnCnt = 0;
}

//必殺技カットインの演出を進める
void PlayScene::UpdateUltCutIn()
{
	float frame = player.GetCutInFrame();	//カットイン中でなければ-1
	float rotY = player.GetRot().y;

	if (frame >= 0.0f)
	{
		m_wasCutIn = true;
		m_whiteRate = CalcCutInWhite(frame);

		//溜めのエフェクト:剣を握ってから白くなり始めるまで。毎フレーム剣のボーンの位置に合わせる
		if (frame >= CUTIN_CHARGE_START && frame < CUTIN_WHITE_OUT_START)
		{
			VECTOR swordPos;
			if (player.GetSwordPos(swordPos) == true)
			{
				if (m_cutInChargeHndl == -1)
				{
					m_cutInChargeHndl = effect.Play(EffectManager::EFFECT_CUTIN_CHARGE, swordPos, rotY);
				}
				else
				{
					effect.SetPos(m_cutInChargeHndl, EffectManager::EFFECT_CUTIN_CHARGE, swordPos, rotY);
				}
			}
		}
		else if (m_cutInChargeHndl != -1)
		{
			//ホワイトアウトが始まったら溜めのエフェクトを止める
			effect.Stop(m_cutInChargeHndl);
			m_cutInChargeHndl = -1;
		}

		//爆発のエフェクト:真っ白になったフレームで1回だけ再生(カメラも同じフレームで決めポーズに切り替わる)
		if (frame >= CUTIN_WHITE_FULL && m_cutInBurstPlayed == false)
		{
			m_cutInBurstHndl = effect.Play(EffectManager::EFFECT_CUTIN_BURST, player.GetPos(), rotY);
			m_cutInBurstPlayed = true;
		}
		//2回目に真っ白になったら爆発のエフェクトを止める
		if (frame >= CUTIN_WHITE2_FULL && m_cutInBurstHndl != -1)
		{
			effect.Stop(m_cutInBurstHndl);
			m_cutInBurstHndl = -1;
		}
		return;
	}

	//カットインが終わった瞬間:残っているエフェクトを止めて、今の白さからゲーム画面で白を引かせる
	if (m_wasCutIn == true)
	{
		float rateAtEnd = m_whiteRate;
		ResetUltCutIn();
		m_whiteReturnStart = rateAtEnd;
		m_whiteReturnCnt = CUTIN_RETURN_FRAMES;
	}

	if (m_whiteReturnCnt > 0)
	{
		m_whiteRate = m_whiteReturnStart * (float)m_whiteReturnCnt / (float)CUTIN_RETURN_FRAMES;
		m_whiteReturnCnt--;
	}
	else
	{
		m_whiteRate = 0.0f;
	}
}

// 終了処理
void PlayScene::Fin()
{
	field.Fin();
	sky.Fin();
	player.Fin();
	fairy.Fin();
	shot.Fin();
	enemy.Fin();
	boss.Fin();
	effect.Fin();

	m_nextScene = 0;	//とりあえずリザルトに
	m_state = INIT;		//念のため最初に戻す
}
