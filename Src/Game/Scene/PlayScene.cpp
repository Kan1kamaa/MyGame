#include"PlayScene.h"

//ボスの出現座標(プレイヤーのスポーン地点から少し離れた場所)
static const VECTOR BOSS_SPAWN_POS = { 0.0f, 0.0f, 300.0f };

//影(シャドウマップ)
static const int   SHADOW_MAP_SIZE = 2048;		//影の細かさ(縦横のピクセル数。必ず2の累乗)
static const float SHADOW_RANGE = 150.0f;		//プレイヤーを中心に、影を描く水平方向の範囲(半径)。広げるほど影が粗くなる
static const float SHADOW_MIN_Y = -10.0f;		//影を描く範囲の高さの下限
static const float SHADOW_MAX_Y = 200.0f;		//影を描く範囲の高さの上限(ボスのジャンプも入るように高め)
static const bool  SHADOW_DEBUG_DRAW = true;	//影の確認用:シャドウマップの中身とライトの情報を画面左上に出す(確認が終わったらfalse)
static const bool  SHADOW_TEST_FIELD_NORMAL = true;	//影の確認用:地面のマテリアルをトゥーンから通常に切り替える(トゥーンだと影が出ないかの確認)

//必殺技カットインの演出タイミング(カットインのアニメの何フレーム目か)
//(Ult_CutInは0〜120フレーム。歩き0〜30、手31〜60、顔61〜89、決めポーズ90〜120。腕と剣も90で持ち替える)
static const float CUTIN_CHARGE_START = 54.0f;		//手が剣を握った瞬間:cutin_chargeを再生(剣のボーンに追従させる)
static const float CUTIN_WHITE_OUT_START = 85.0f;	//ホワイトアウト開始:画面を白くしていく(cutin_chargeはカットイン終了まで続ける)
static const float CUTIN_WHITE_FULL = 90.0f;		//真っ白:決めポーズのカメラに切り替わる。同じフレームでcutin_burstを再生
static const float CUTIN_WHITE_IN_END = 96.0f;		//白が引ききる
static const float CUTIN_WHITE2_START = 112.0f;		//2回目のホワイトアウト開始
static const float CUTIN_WHITE2_FULL = 120.0f;		//真っ白:cutin_burstを止める(ゲームに戻る)
static const int   CUTIN_RETURN_FRAMES = 12;		//カットイン終了後、ゲーム画面で白が引くまでのフレーム数

//必殺技の斬撃中のカメラ(キャラの斜め後ろから、少し見下ろして追いかける)
static const float ULT_CAM_DISTANCE = 85.0f;		//注視点からカメラまでの距離(通常のカメラは50)
static const float ULT_CAM_PITCH = 0.63f;			//見下ろす角度(ラジアン。約36度)
static const float ULT_CAM_YAW_OFFSET = 0.70f;		//真後ろから横へずらす角度(ラジアン。約40度。マイナスにすると反対側の斜め後ろ)
static const float ULT_CAM_FOLLOW = 0.15f;			//注視点が腰を追いかける速さ(1.0で遅れなし)
static const int   ULT_CAM_RETURN_FRAMES = 30;		//斬撃が終わってから通常のカメラに戻るまでのフレーム数

//必殺技の斬撃(後半)のエフェクトのタイミング
//(斬撃が始まってから何フレーム目か。60fpsで数えるので、Effekseerのタイムラインと同じ数え方)
static const int   ULT_SLASH_START = 0;				//star_bladeを再生(剣のボーンに貼りつける)。傷の中心と向きもここで決める
static const int   ULT_SCAR_START = 12;				//star_slash(傷)を傷の中心に再生(剣を振り始めるのに合わせて遅らせる)
static const float ULT_SCAR_SPEED = 0.7f;			//star_slashの再生速度(1.0=そのまま。小さいほど傷がゆっくり増える)
static const int   ULT_FINISH_FRAME = 124;			//star_bladeをStopRootで止める、star_finishを傷と同じ位置・向きで再生
static const int   ULT_IMPACT_FRAME = 130;			//画面の黄色い白飛びとカメラの揺れを開始(star_finishの6フレーム後)
static const float ULT_SCAR_FORWARD = 40.0f;		//傷の中心を、斬撃開始時のキャラの正面へどれだけ離すか(仮の値)
static const int   ULT_FLASH_IN = 4;				//白飛び:明るくなるまでのフレーム数
static const int   ULT_FLASH_OUT = 20;				//白飛び:明るさが引くまでのフレーム数
static const int   ULT_SHAKE_FRAMES = 20;			//揺れる長さ(フレーム数)
static const float ULT_SHAKE_POWER = 6.0f;			//揺れの大きさ
static const int   FLASH_COLOR_R = 255;				//白飛びの色(黄色寄りの白)
static const int   FLASH_COLOR_G = 230;
static const int   FLASH_COLOR_B = 140;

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


//必殺技のカットイン中かどうか(カットインのアニメを再生中なら、GetCutInFrameが0以上になる)
bool PlayScene::IsCutIn() const
{
	if (player.GetCutInFrame() >= 0.0f)
	{
		return true;
	}
	return false;
}

// 描画処理
void PlayScene::Draw()
{
	//必殺技のカットイン中は、HUDやロックオンの印を出さない(演出の邪魔になるため)
	bool isCutIn = IsCutIn();

	//カットイン専用の背景を出すか(mv1がまだ無いときは、今までどおりフィールドを出す)
	bool useCutInStage = false;
	if (isCutIn == true && cutInStage.IsLoaded() == true)
	{
		useCutInStage = true;
	}

	if (useCutInStage == true)
	{
		//カットイン中は星空の空間にキャラだけを映す(フィールド・敵・精霊などは出さない)
		cutInStage.Draw();
		player.DrawPL();
	}
	else
	{
		if (m_shadowHndl != -1)
		{
			//影を描く範囲を、プレイヤーの周りに合わせる(毎フレーム合わせ直して、どこにいても影が出るようにする)
			VECTOR playerPos = player.GetPos();
			SetShadowMapDrawArea(m_shadowHndl,
				VGet(playerPos.x - SHADOW_RANGE, SHADOW_MIN_Y, playerPos.z - SHADOW_RANGE),
				VGet(playerPos.x + SHADOW_RANGE, SHADOW_MAX_Y, playerPos.z + SHADOW_RANGE));

			//影用の描画:影を落とすもの(キャラクター)だけを描く。地面と空は描かない
			ShadowMap_DrawSetup(m_shadowHndl);
			player.DrawPL();
			fairy.Draw();
			enemy.Draw();
			boss.DrawModelOnly();
			ShadowMap_DrawEnd();
		}

		//空は影を受けないので、シャドウマップを使わずに先に描く
		sky.Draw();

		//影を受けるものを、シャドウマップを使って描く
		//(影の確認用:確認表示中にF1キーを押している間は、シャドウマップを使わずに描く)
		bool isShadowOffTest = false;
		if (SHADOW_DEBUG_DRAW == true && CheckHitKey(KEY_INPUT_F1) != 0)
		{
			isShadowOffTest = true;
		}
		if (isShadowOffTest == false)
		{
			SetUseShadowMap(0, m_shadowHndl);
		}
		//(影の確認用:確認表示中にF2キーを押している間は、ライトを真下から上向きに当てる。法線が裏返っていないかの確認)
		VECTOR savedLightDir = GetLightDirection();
		bool isLightUpTest = false;
		if (SHADOW_DEBUG_DRAW == true && CheckHitKey(KEY_INPUT_F2) != 0)
		{
			isLightUpTest = true;
			SetLightDirection(VGet(0.0f, 1.0f, 0.0f));
		}
		field.Draw();
		player.DrawPL();
		fairy.Draw();
		enemy.Draw();
		boss.Draw();
		SetUseShadowMap(0, -1);
		if (isLightUpTest == true)
		{
			SetLightDirection(savedLightDir);
		}
		//どの確認をしているかを画面に出す
		if (isShadowOffTest == true)
		{
			DrawFormatString(400, 260, GetColor(255, 80, 80), "F1: 影なし");
		}
		if (isLightUpTest == true)
		{
			DrawFormatString(400, 280, GetColor(255, 80, 80), "F2: ライトを下から上へ");
		}

		if (isCutIn == false)
		{
			player.DrawHUD();
		}
		shot.Draw();
		camera.Draw();
	}
	//GameCollision::DrawExplosionDebug();	//爆発の範囲の表示(デバッグ用)
	effect.Draw();
	if (isCutIn == false)
	{
		lockon.Draw();
	}

	//影の確認用(デバッグ):シャドウマップの中身と、ライトの情報を表示する
	if (SHADOW_DEBUG_DRAW == true)
	{
		if (m_shadowHndl != -1)
		{
			TestDrawShadowMap(m_shadowHndl, 0, 0, 256, 256);
		}
		VECTOR lightDir = GetLightDirection();
		DrawFormatString(0, 260, GetColor(255, 255, 0), "shadow:%d light:%d dir(%.2f, %.2f, %.2f)",
			m_shadowHndl, GetLightEnable(), lightDir.x, lightDir.y, lightDir.z);
		//ライトの色(拡散光dif・環境光amb)
		COLOR_F lightDif = GetLightDifColor();
		COLOR_F lightAmb = GetLightAmbColor();
		DrawFormatString(0, 280, GetColor(255, 255, 0), "light dif(%.2f %.2f %.2f) amb(%.2f %.2f %.2f)",
			lightDif.r, lightDif.g, lightDif.b, lightAmb.r, lightAmb.g, lightAmb.b);
		//地面のモデルの、最初の3つのマテリアルの色(拡散dif・環境amb・自己発光emi)
		int materialNum = MV1GetMaterialNum(field.m_hndl);
		for (int i = 0; i < materialNum && i < 3; i++)
		{
			COLOR_F dif = MV1GetMaterialDifColor(field.m_hndl, i);
			COLOR_F amb = MV1GetMaterialAmbColor(field.m_hndl, i);
			COLOR_F emi = MV1GetMaterialEmiColor(field.m_hndl, i);
			DrawFormatString(0, 300 + i * 20, GetColor(255, 255, 0), "field mat%d type:%d dif(%.2f %.2f %.2f) amb(%.2f %.2f %.2f) emi(%.2f %.2f %.2f)",
				i, MV1GetMaterialType(field.m_hndl, i), dif.r, dif.g, dif.b, amb.r, amb.g, amb.b, emi.r, emi.g, emi.b);
		}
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

	//必殺技の白飛び(加算で色を重ねるので、明るい所ほど白く飛ぶ)
	if (m_flashRate > 0.0f)
	{
		int screenW = 0;
		int screenH = 0;
		GetDrawScreenSize(&screenW, &screenH);
		SetDrawBlendMode(DX_BLENDMODE_ADD, (int)(255.0f * m_flashRate));
		DrawBox(0, 0, screenW, screenH, GetColor(FLASH_COLOR_R, FLASH_COLOR_G, FLASH_COLOR_B), TRUE);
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
	ResetUltSlash();
	m_flashCnt = 0;
	m_flashRate = 0.0f;
	m_shakeCnt = 0;

	//影(シャドウマップ)を作る。まだ作っていない時だけ
	if (m_shadowHndl == -1)
	{
		m_shadowHndl = MakeShadowMap(SHADOW_MAP_SIZE, SHADOW_MAP_SIZE);
	}
	//影の向きは、今のライトの向きに合わせる(モデルの明暗と、影の落ちる向きをそろえる)
	SetShadowMapLightDirection(m_shadowHndl, GetLightDirection());

	m_state = LOAD;
}

//ロード
void PlayScene::Load()
{
	field.Load();
	//影の確認用:地面のマテリアルを通常に切り替える(mv1のファイルは変えず、読み込んだ後のモデルだけ変える)
	if (SHADOW_TEST_FIELD_NORMAL == true)
	{
		MV1SetMaterialTypeAll(field.m_hndl, DX_MATERIAL_TYPE_NORMAL);
	}
	sky.Load();
	cutInStage.Load();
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
	//必殺技のカットイン中は、プレイヤー以外(精霊・弾・敵・ボス・ロックオン・当たり判定)を止める
	bool isCutIn = IsCutIn();

	if (camera.GetCameraID() == 0)
	{
		//先にマウスでカメラを回し、移動がこのフレームのカメラ向きを使うようにする
		//(カットイン中は回さない。裏で回すと、そのあとの斬撃カメラの向きまでずれるため)
		if (isCutIn == false)
		{
			if (lockon.IsLocked() == true)
			{
				camera.UpdateLockOn(player.GetPos(), lockon.GetTargetPos());
			}
			else
			{
				camera.UpdateLook();
			}
		}
		player.Step(camera.GetYaw(), lockon.IsLocked(), lockon.GetTargetPos());
		if (isCutIn == false)
		{
			fairy.Step(player.GetPos(), player.GetRot().y, lockon.IsLocked(), lockon.GetTargetPos());
			shot.Step();
			enemy.Step(player.GetPos());
			boss.Step(player.GetPos());
		}
		sky.Step();
		//ロックオンの対象もカットイン中は変えない
		if (isCutIn == false)
		{
			lockon.Step(enemy, boss, player.GetPos(), camera.GetYaw());
		}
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

	//各種当たり判定(カットイン中は止める。止めないと、残っている精霊のスキルなどで止まった敵にダメージが入る)
	if (isCutIn == false)
	{
		GameCollision::CheckHitEnemyToShot(enemy, shot);
		GameCollision::CheckHitEnemyAttackToPlayer(enemy, player);
		GameCollision::CheckHitPlayerAttackToEnemy(player, enemy);
		GameCollision::CheckHitBossToShot(boss, shot);
		GameCollision::CheckHitBossAttackToPlayer(boss, player);
		GameCollision::CheckHitPlayerAttackToBoss(player, boss);
		GameCollision::CheckHitFairySkillToEnemy(fairy, enemy, effect);
		GameCollision::CheckHitFairySkillToBoss(fairy, boss, effect);
		//スキルの判定で記録された爆発(過負荷)を処理する
		GameCollision::ProcessExplosion(enemy, boss, effect);
		GameCollision::ProcessShockEffectManager(enemy, boss, effect);
	}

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
	//必殺技のカットイン中は、プレイヤー以外のアニメ(精霊・弾・敵・ボス)を止める
	bool isCutIn = IsCutIn();

	field.Update();
	sky.Update(player.GetPos());
	player.Update();
	//カットイン用の背景をキャラと同じ位置・向きに置く(キャラの行列はplayer.Update()の後に読む)
	cutInStage.Update(player.GetModelMatrix());
	if (isCutIn == false)
	{
		fairy.Update();
		shot.Update();
		enemy.Update();
		boss.Update();
	}
	camera.Update();
	//必殺技のカットイン中は、通常のカメラ設定をモーション側のカメラで上書きする
	//(player.Update()でアニメが進んだ後、かつcamera.Update()の後に行うこと)
	VECTOR cutPos, cutTarget;
	if (player.GetCutInCamera(cutPos, cutTarget) == true)
	{
		SetCameraPositionAndTarget_UpVecY(cutPos, cutTarget);
	}
	//斬撃中は斜め後ろからのカメラにする
	UpdateUltCamera();
	//カットイン中のエフェクトと白さを進める(手のボーンの位置はplayer.Update()の後に読む)
	UpdateUltCutIn();
	//斬撃のエフェクトを進める(剣のボーンの位置はplayer.Update()の後に読む)
	UpdateUltSlash();
	UpdateScreenFlash();
	//揺れは、カメラの設定(通常・カットイン・斬撃)がすべて終わった最後にずらす
	UpdateShake();
	//エフェクトはカットイン中も進める(UpdateEffekseer3Dは全エフェクトをまとめて進めるので、
	//ここで止めるとカットインのエフェクトまで止まる。精霊などの当たり判定はStep()で止めてある)
	effect.Update();
}

//斬撃のエフェクトをすべてやめて、最初の状態に戻す
void PlayScene::ResetUltSlash()
{
	effect.StopRoot(m_ultBladeHndl);
	m_ultBladeHndl = -1;
	m_ultSlashPlayed = false;
	m_ultScarPlayed = false;
	m_ultFinishPlayed = false;
	m_ultImpactStarted = false;
	m_wasUlt = false;
	m_ultTick = 0;
}

//必殺技の斬撃(後半)のエフェクトを進める
void PlayScene::UpdateUltSlash()
{
	//斬撃中かどうかだけアニメから調べる(タイミングはアニメのフレームではなく、経過フレームで数える)
	if (player.GetUltFrame() >= 0.0f)
	{
		m_wasUlt = true;
		int tick = m_ultTick;	//斬撃が始まってから何フレーム目か(最初のフレームが0)
		m_ultTick++;

		//0フレーム:star_bladeを剣に出す。傷の中心と向きも、ここで1回だけ決めて覚えておく
		//(star_slashとstar_finishは、この位置・向きに出す)
		if (tick >= ULT_SLASH_START && m_ultSlashPlayed == false)
		{
			VECTOR playerPos = player.GetPos();
			m_ultScarRotY = player.GetRot().y;
			VECTOR forward = { -sinf(m_ultScarRotY), 0.0f, -cosf(m_ultScarRotY) };
			m_ultScarPos = VAdd(playerPos, VScale(forward, ULT_SCAR_FORWARD));
			m_ultScarPos.y = Field::GetGroundHeight(m_ultScarPos.x, m_ultScarPos.z);

			m_ultBladeHndl = effect.Play(EffectManager::EFFECT_STAR_BLADE, playerPos, m_ultScarRotY);
			m_ultSlashPlayed = true;
		}

		//傷:剣を振り始めるのに合わせて遅らせて出し、モーションに合うよう再生速度も落とす
		if (tick >= ULT_SCAR_START && m_ultScarPlayed == false)
		{
			int scarHndl = effect.Play(EffectManager::EFFECT_STAR_SLASH, m_ultScarPos, m_ultScarRotY);
			effect.SetSpeed(scarHndl, ULT_SCAR_SPEED);
			m_ultScarPlayed = true;
		}

		//star_bladeは、毎フレーム剣のボーンの位置と向きに貼りつける
		if (m_ultBladeHndl != -1)
		{
			MATRIX swordMatrix;
			if (player.GetSwordMatrix(swordMatrix) == true)
			{
				effect.SetMatrix(m_ultBladeHndl, EffectManager::EFFECT_STAR_BLADE, swordMatrix);
			}
		}

		//ULT_FINISH_FRAME:star_bladeを止めて、star_finishを傷と同じ位置・向きに出す
		if (tick >= ULT_FINISH_FRAME && m_ultFinishPlayed == false)
		{
			effect.StopRoot(m_ultBladeHndl);
			m_ultBladeHndl = -1;
			effect.Play(EffectManager::EFFECT_STAR_FINISH, m_ultScarPos, m_ultScarRotY);
			m_ultFinishPlayed = true;
		}

		//ULT_IMPACT_FRAME:画面の黄色い白飛びとカメラの揺れ
		if (tick >= ULT_IMPACT_FRAME && m_ultImpactStarted == false)
		{
			StartScreenFlash(ULT_FLASH_IN, ULT_FLASH_OUT);
			StartShake(ULT_SHAKE_FRAMES, ULT_SHAKE_POWER);
			m_ultImpactStarted = true;
		}
		return;
	}

	//斬撃が終わった瞬間:star_bladeが残っていたら止める(star_slashとstar_finishは最後まで再生させる)
	if (m_wasUlt == true)
	{
		ResetUltSlash();
	}
}

//画面の白飛びを始める
void PlayScene::StartScreenFlash(int inFrames, int outFrames)
{
	m_flashInFrames = inFrames;
	m_flashOutFrames = outFrames;
	m_flashCnt = inFrames + outFrames;
}

//白飛びを1フレーム進める
void PlayScene::UpdateScreenFlash()
{
	if (m_flashCnt <= 0)
	{
		m_flashRate = 0.0f;
		return;
	}

	int elapsed = m_flashInFrames + m_flashOutFrames - m_flashCnt;	//始まってから何フレーム目か
	if (elapsed < m_flashInFrames)
	{
		//だんだん明るくなる
		m_flashRate = (float)(elapsed + 1) / (float)m_flashInFrames;
	}
	else
	{
		//だんだん明るさが引く
		m_flashRate = (float)m_flashCnt / (float)m_flashOutFrames;
	}
	m_flashCnt--;
}

//カメラの揺れを始める
void PlayScene::StartShake(int frames, float power)
{
	m_shakeFrames = frames;
	m_shakeCnt = frames;
	m_shakePower = power;
}

//カメラの揺れを1フレーム進める
void PlayScene::UpdateShake()
{
	if (m_shakeCnt <= 0)
	{
		return;
	}

	//残りが少なくなるほど小さく揺らす
	float power = m_shakePower * (float)m_shakeCnt / (float)m_shakeFrames;

	//-power〜+powerのランダムな量だけ、カメラの位置と注視点を同じだけずらす(向きは変えずに揺らす)
	VECTOR offset;
	offset.x = ((float)GetRand(2000) / 1000.0f - 1.0f) * power;
	offset.y = ((float)GetRand(2000) / 1000.0f - 1.0f) * power;
	offset.z = ((float)GetRand(2000) / 1000.0f - 1.0f) * power;
	VECTOR pos = VAdd(GetCameraPosition(), offset);
	VECTOR target = VAdd(GetCameraTarget(), offset);
	SetCameraPositionAndTarget_UpVecY(pos, target);

	m_shakeCnt--;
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
			//カメラを置く向きは、斬撃開始時のキャラの斜め後ろ(途中でキャラが向きを変えても回らないよう固定)
			//キャラの後ろ向きは(sin(rot.y), 0, cos(rot.y))。そこからULT_CAM_YAW_OFFSETだけ横へ回す
			float camYaw = player.GetRot().y + ULT_CAM_YAW_OFFSET;
			m_ultCamDir = VGet(sinf(camYaw), 0.0f, cosf(camYaw));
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

		//溜めのエフェクト:剣を握ってから、カットインが終わるまで出し続ける。毎フレーム剣のボーンの位置に合わせる
		//(止めるのは、カットインが終わった瞬間のResetUltCutIn())
		if (frame >= CUTIN_CHARGE_START)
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
	cutInStage.Fin();
	player.Fin();
	fairy.Fin();
	shot.Fin();
	enemy.Fin();
	boss.Fin();
	effect.Fin();

	//影(シャドウマップ)を破棄する
	if (m_shadowHndl != -1)
	{
		DeleteShadowMap(m_shadowHndl);
		m_shadowHndl = -1;
	}

	m_nextScene = 0;	//とりあえずリザルトに
	m_state = INIT;		//念のため最初に戻す
}
