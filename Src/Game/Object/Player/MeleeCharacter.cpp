#include "MeleeCharacter.h"
#include "../../System/ModelUtil.h"

namespace {
	const float ANIM_SPEED = 0.50f;	  //アニメーションの速度
	const float ATTACK_DIST = 15.0f;     //プレイヤーの前に出す距離
	const float COMBO_CHAIN_RATIO = 0.9f; //この割合を過ぎたら次の段へつなげられる(モーション終盤)
	const float LUNGE_WINDOW_RATIO = 0.35f; //攻撃モーションの最初のこの割合の間だけ踏み込む
	const float LUNGE_SPEED = 1.0f;         //踏み込みの速さ
	const float RUNSTART_LUNGE_SPEED = 0.8f; //走り出しモーション中に前方へ加速する量(通常の移動速度に上乗せ)
	const float JUMP_ATTACK_BOOST = 5.0f;   //空中攻撃開始時に与える上向きの速度(最後まで空中で出せるように)

	const char* WEAPON_FILE_PATH = "Data/Models/Weapon/GreatSword.mv1"; //剣のモデルファイル
	const char* HAND_FRAME_NAME_L = "Hand.L"; //左手のボーン名
	const char* HAND_FRAME_NAME_R = "Hand.R"; //右手のボーン名
	const char* CAM_POS_FRAME_NAME = "Cam_Pos";       //カットイン用:カメラを置く位置のボーン名
	const char* CAM_TARGET_FRAME_NAME = "Cam_Target"; //カットイン用:カメラが見る位置のボーン名
	const char* WEAPON_ULT_FRAME_NAME = "Weapon_Ult"; //必殺技中に剣を置くボーン名(Blenderの剣はこのボーンの子)
	const char* HIPS_FRAME_NAME = "hips";             //腰のボーン名
	//Weapon_Ultの補正行列を求めるときに使う、必殺技(斬撃)のアニメのフレーム。
	//このフレームではBlenderの剣が右手でふつうに握られているので、右手に持たせたときと同じ位置になるように合わせる
	const float WEAPON_ULT_REF_FRAME = 56.0f;
	//カットインの表情のシェイプ名
	const char* SHAPE_BLINK_NAME = "EYE_Blink";
	const char* SHAPE_ANGRY_NAME = "BRM_Angry";
	const float WEAPON_SCALE = 1.0f / 8.0f;  //刀のモデルのサイズ調整倍率
	//右手用の補正(通常攻撃・スキル・必殺技で使う刀)
	const float WEAPON_ROT_X = DX_PI_F/2;         //刀の傾き(前後)の補正。X軸まわりに90度回す
	const float WEAPON_ROT_Y = DX_PI_F;      //刀の向き(左右)の補正
	const float WEAPON_ROT_Z = 0.0f;         //刃の向き(刀身に沿った回転)の補正

	//左手用の補正(ジャンプ攻撃の両手持ちでだけ使う刀)。
	const float WEAPON_ROT_X_L = 0.0f;
	const float WEAPON_ROT_Y_L = DX_PI_F;
	const float WEAPON_ROT_Z_L = DX_PI_F;    //180度反転

	//攻撃の倍率
	static const int ATTACK1_POWER = 15;
	static const int ATTACK2_POWER = 20;
	static const int ATTACK3_POWER = 35;
	static const int JUMPATTACK_POWER = 50;
	static const int SKILL_POWER = 70;
	static const int ULT_POWER = 200;
	//アニメーション一覧
	enum tagAnim {
		ANIMID_ATTACK1,		//攻撃1モーション
		ANIMID_ATTACK2,		//攻撃2モーション
		ANIMID_ATTACK3,		//攻撃3モーション
		ANIMID_DAMAGE,		//被弾モーション
		ANIMID_DAMAGE2,		//被弾モーション大
		ANIMID_DEATH,		//死亡モーション
		ANIMID_IDLE,	    //待機モーション
		ANIMID_JUMPATTACK,	//ジャンプ攻撃モーション
		ANIMID_JUMPFALL,    //落下モーション
		ANIMID_JUMPRAND,    //着地モーション
		ANIMID_JUMPRISE,    //上昇モーション
		ANIMID_JUMSTART,    //ジャンプ開始モーション
		ANIMID_RUN,			//走りモーション
		ANIMID_RUNSTART,    //走り出しモーション
		ANIMID_SKILL,       //スキルモーション
		ANIMID_TPAUSE,      //Tポーズモーション
		ANIMID_ULT,         //必殺技モーション(後半の斬撃。ゲームカメラ)
		ANIMID_ULT_CUTIN,   //必殺技カットイン(前半。Cam_Pos/Cam_Targetのカメラ)
		ANIMID_WALK,		//歩きモーション
		

		ANIMID_NUM	// 全アニメーション数
	};
}

//----------------------
//	コンストラクタ
//----------------------
MeleeCharacter::MeleeCharacter() : m_comboStage(0), m_prevAttackInput(false), m_comboQueued(false),
m_attackStarted(false), m_weaponHndl(-1), m_weaponHndl2(-1), m_handFrameIndexL(-1), m_handFrameIndexR(-1),
m_effectRequest(-1), m_camPosIndex(-1), m_camTargetIndex(-1), m_weaponUltIndex(-1), m_hipsIndex(-1),
m_weaponUltAdjust(MGetIdent()), m_isFaceActive(false), m_blinkShapeNum(0), m_angryShapeNum(0)
{
}

//初期化
void MeleeCharacter::Init()
{
	ActorBase::Init();
	m_effectRequest = -1;
	m_comboStage = 0;
	m_prevAttackInput = false;
	m_comboQueued = false;
	m_attackStarted = false;
}

//データロード
void MeleeCharacter::Load()
{
	if (m_hndl == -1)
	{
		m_hndl = MV1LoadModel("Data/Models/Player/charcter/charcter.mv1");
		BrightenModelAmbient(m_hndl);
		//SetModelOutline(m_hndl, 0.0f, 0.0f, 0.0f);
		RequestLoopAnim(ANIMID_IDLE, ANIM_SPEED);

		//左手・右手のボーン番号を調べておく(見つからなければ-1のまま)
		m_handFrameIndexL = MV1SearchFrame(m_hndl, HAND_FRAME_NAME_L);
		m_handFrameIndexR = MV1SearchFrame(m_hndl, HAND_FRAME_NAME_R);
		m_camPosIndex = MV1SearchFrame(m_hndl, CAM_POS_FRAME_NAME);
		m_camTargetIndex = MV1SearchFrame(m_hndl, CAM_TARGET_FRAME_NAME);
		m_weaponUltIndex = MV1SearchFrame(m_hndl, WEAPON_ULT_FRAME_NAME);
		m_hipsIndex = MV1SearchFrame(m_hndl, HIPS_FRAME_NAME);

		//カットインの表情に使うシェイプを探しておく
		m_blinkShapeNum = SearchShapes(SHAPE_BLINK_NAME, m_blinkShape);
		m_angryShapeNum = SearchShapes(SHAPE_ANGRY_NAME, m_angryShape);
		m_isFaceActive = false;

		SetupWeaponUltAdjust();
	}

	if (m_weaponHndl == -1)
	{
		m_weaponHndl = MV1LoadModel(WEAPON_FILE_PATH);
		//右手用はデータを共有した複製を作る(ジャンプ攻撃の両手持ちで使う)
		m_weaponHndl2 = MV1DuplicateModel(m_weaponHndl);
		BrightenModelAmbient(m_weaponHndl);
		BrightenModelAmbient(m_weaponHndl2);
	}
}

//Weapon_Ultボーンから剣を置くための補正行列を求める
//必殺技のアニメのWEAPON_ULT_REF_FRAMEでは、Blenderの剣が右手でふつうに握られている。
//そのフレームで「右手に持たせたときの剣の行列」と一致するように、Weapon_Ultボーンとの差を補正行列として覚えておく。
//(Blenderの剣のモデルの向きとゲームの剣のモデルの向きの違いを、計算で吸収するため)
void MeleeCharacter::SetupWeaponUltAdjust()
{
	m_weaponUltAdjust = MGetIdent();
	if (m_weaponUltIndex < 0 || m_handFrameIndexR < 0)
	{
		return;
	}

	//今のアニメ(待機)を一時的に0%にして、必殺技のアニメだけの姿勢にする
	if (m_animData.m_attachID != -1)
	{
		MV1SetAttachAnimBlendRate(m_hndl, m_animData.m_attachID, 0.0f);
	}
	int attachID = MV1AttachAnim(m_hndl, ANIMID_ULT);
	if (attachID != -1)
	{
		MV1SetAttachAnimTime(m_hndl, attachID, WEAPON_ULT_REF_FRAME);

		MATRIX handMatrix = MV1GetFrameLocalWorldMatrix(m_hndl, m_handFrameIndexR);
		MATRIX weaponMatrix = MV1GetFrameLocalWorldMatrix(m_hndl, m_weaponUltIndex);

		//右手に持たせるときの補正(UpdateWeaponと同じ)
		MATRIX handAdjust = MMult(MMult(MMult(MGetScale(VGet(WEAPON_SCALE, WEAPON_SCALE, WEAPON_SCALE)),
			MGetRotX(WEAPON_ROT_X)), MGetRotY(WEAPON_ROT_Y)), MGetRotZ(WEAPON_ROT_Z));

		//剣 = handAdjust * 右手 = (handAdjust * 右手 * Weapon_Ultの逆行列) * Weapon_Ult
		m_weaponUltAdjust = MMult(MMult(handAdjust, handMatrix), MInverse(weaponMatrix));

		MV1DetachAnim(m_hndl, attachID);
	}

	//待機アニメを元に戻す
	if (m_animData.m_attachID != -1)
	{
		MV1SetAttachAnimBlendRate(m_hndl, m_animData.m_attachID, m_animData.m_blendRate);
	}
}

//指定した名前のシェイプをすべて探す(顔のメッシュが複数あると同じ名前のシェイプが複数ある)
int MeleeCharacter::SearchShapes(const char* name, int* indices) const
{
	int found = 0;
	int shapeNum = MV1GetShapeNum(m_hndl);
	for (int i = 0; i < shapeNum && found < FACE_SHAPE_MAX; i++)
	{
		const TCHAR* shapeName = MV1GetShapeName(m_hndl, i);
		if (shapeName != NULL && strcmp(shapeName, name) == 0)
		{
			indices[found] = i;
			found++;
		}
	}
	return found;
}

//シェイプの値をまとめて設定する
void MeleeCharacter::SetShapes(const int* indices, int num, float rate)
{
	for (int i = 0; i < num; i++)
	{
		MV1SetShapeRate(m_hndl, indices[i], rate);
	}
}

namespace {
	//カットインの表情のキー(フレーム, 値)。BlenderのUlt_Faceアクションと同じ値
	struct FaceKey { float frame; float value; };
	const FaceKey BLINK_KEYS[] = {
		{ 0.0f, 0.0f }, { 60.0f, 0.0f }, { 61.0f, 1.0f }, { 87.6f, 1.0f },
		{ 89.8f, 0.35f }, { 92.0f, 0.0f }, { 93.0f, 0.12f }, { 120.0f, 0.12f },
	};
	const FaceKey ANGRY_KEYS[] = {
		{ 0.0f, 0.0f }, { 89.8f, 0.0f }, { 92.0f, 0.3f }, { 93.0f, 0.35f }, { 120.0f, 0.35f },
	};

	//キーの間を直線でつないで、指定フレームの値を求める
	float SampleFaceKeys(const FaceKey* keys, int num, float frame)
	{
		if (frame <= keys[0].frame)
		{
			return keys[0].value;
		}
		for (int i = 0; i < num - 1; i++)
		{
			if (frame < keys[i + 1].frame)
			{
				float t = (frame - keys[i].frame) / (keys[i + 1].frame - keys[i].frame);
				return keys[i].value + (keys[i + 1].value - keys[i].value) * t;
			}
		}
		return keys[num - 1].value;
	}
}

//カットイン中の表情をアニメのフレームに合わせて設定する(表情のアクションはFBXに書き出されないのでコードで動かす)
void MeleeCharacter::UpdateUltFace()
{
	if (IsUltCutIn() == true)
	{
		float frame = m_animData.m_nowFrm;
		SetShapes(m_blinkShape, m_blinkShapeNum,
			SampleFaceKeys(BLINK_KEYS, sizeof(BLINK_KEYS) / sizeof(BLINK_KEYS[0]), frame));
		SetShapes(m_angryShape, m_angryShapeNum,
			SampleFaceKeys(ANGRY_KEYS, sizeof(ANGRY_KEYS) / sizeof(ANGRY_KEYS[0]), frame));
		m_isFaceActive = true;
		return;
	}

	//カットインが終わったら表情を元に戻す(1回だけ)
	if (m_isFaceActive == true)
	{
		SetShapes(m_blinkShape, m_blinkShapeNum, 0.0f);
		SetShapes(m_angryShape, m_angryShapeNum, 0.0f);
		m_isFaceActive = false;
	}
}

//終了処理
void MeleeCharacter::Fin()
{
	ObjectBase::Fin(); //自分のモデルの後片付け

	if (m_weaponHndl != -1)
	{
		MV1DeleteModel(m_weaponHndl);
		m_weaponHndl = -1;
	}

	if (m_weaponHndl2 != -1)
	{
		MV1DeleteModel(m_weaponHndl2);
		m_weaponHndl2 = -1;
	}
}

//指定した段の攻撃モーションを開始する
void MeleeCharacter::StartAttack(int stage)
{
	m_comboStage = stage;
	m_attackStarted = true;
	m_comboQueued = false;
	//ANIMID_ATTACK1を基準に段数分ずらして再生(ループさせず最終フレームで止める)
	RequestAnim(ANIMID_ATTACK1 + (stage - 1), ANIM_SPEED);
	m_effectRequest = stage -= 1;
}

//ジャンプ開始モーションを再生する
void MeleeCharacter::StartJump()
{
	RequestAnim(ANIMID_JUMSTART, ANIM_SPEED);
}

//空中攻撃モーションを再生する。velocityYに上向きの速度を入れて、最後まで空中で出し切れるようにする
void MeleeCharacter::StartJumpAttack(float& velocityY)
{
	RequestAnim(ANIMID_JUMPATTACK, ANIM_SPEED);
	m_effectRequest = EffectManager::EFFECT_SWORDJUMPATTACK;
	velocityY = JUMP_ATTACK_BOOST;
}

//スキルモーションを再生する
void MeleeCharacter::StartSkill()
{
	RequestAnim(ANIMID_SKILL, ANIM_SPEED);
	m_effectRequest = EffectManager::EFFECT_SWORDSKILL;
}

//必殺技を開始する(まずカットインを再生し、終わったらStartUltAttackで後半へ)
void MeleeCharacter::StartUlt()
{
	RequestAnim(ANIMID_ULT_CUTIN, ANIM_SPEED);
}

//必殺技の後半(斬撃)を開始する。カットインからはカメラが切り替わるので混ぜずに切り替える
void MeleeCharacter::StartUltAttack()
{
	RequestAnimNoBlend(ANIMID_ULT, ANIM_SPEED);
	m_attackStarted = true;
	m_effectRequest = EffectManager::EFFECT_SWORDULT;
}

//被弾モーションを再生する
void MeleeCharacter::StartDamege()
{
	RequestAnim(ANIMID_DAMAGE, ANIM_SPEED);
}

//被弾モーション大を再生する
void MeleeCharacter::StartDamege2()
{
	RequestAnim(ANIMID_DAMAGE2, ANIM_SPEED);
}

//死亡モーションを再生する
void MeleeCharacter::StartDeath()
{
	m_comboStage = 0;
	m_comboQueued = false;
	RequestAnim(ANIMID_DEATH, ANIM_SPEED);
}

//アニメーション状態の更新
void MeleeCharacter::UpdateAnimState(bool isAttackInput, bool isMoveInput, bool isRunInput,
	bool isGrounded, float& velocityY, bool isJumpTrigger,
	bool isSkillTrigger, bool isUltTrigger)
{
	//isAttackInput(今押されているか)がtrueで、m_prevAttackInput(前フレームで押されていたか)がfalseのとき、
	//つまり「今フレームで新しく押された」ときだけisAttackTriggerがtrueになる
	bool isAttackTrigger = false;
	if (isAttackInput == true)
	{
		if (m_prevAttackInput == false)
		{
			isAttackTrigger = true;
		}
	}
	m_prevAttackInput = isAttackInput; //次のフレームのために、今回の状態を覚えておく

	//地上にいる(待機・歩き・走り)ときだけジャンプ・スキル・必殺技を受け付ける
	//※isGroundedは重力適用後(=ジャンプ開始直後は既に空中扱い)の値なのでここでは使わない
	bool isGroundedState = false;
	if (m_animData.m_index == ANIMID_IDLE)
	{
		isGroundedState = true;
	}
	if (m_animData.m_index == ANIMID_WALK)
	{
		isGroundedState = true;
	}
	if (m_animData.m_index == ANIMID_RUN)
	{
		isGroundedState = true;
	}

	//isJumpTriggerがtrueで(=スペースキーを押した瞬間で)、isGroundedStateもtrueなら(=地上にいるなら)ジャンプを開始する
	if (isJumpTrigger == true && isGroundedState == true)
	{
		StartJump();
		return; //ジャンプを開始したので、この下のswitch文(待機/歩き/走りなどの処理)は今回はスキップする
	}

	//isSkillTriggerがtrueで(=Eキーを押した瞬間で)、isGroundedStateもtrueなら、スキルを開始する
	if (isSkillTrigger == true && isGroundedState == true)
	{
		StartSkill();
		return;
	}

	//isUltTriggerがtrueで(=Rキーを押した瞬間で)、isGroundedStateもtrueなら、必殺技を開始する
	if (isUltTrigger == true && isGroundedState == true)
	{
		StartUlt();
		return;
	}

	

	//m_animData.m_indexは「今再生中のアニメ番号」。これで今の状態(待機/歩き/走り/攻撃/ジャンプ)を判断している
	switch (m_animData.m_index)
	{
	case ANIMID_IDLE: //今は待機モーション中
		//isAttackTriggerがtrueなら(=左クリックを押した瞬間なら)1段目の攻撃を開始する
		if (isAttackTrigger == true)
		{
			StartAttack(1);
		}
		//攻撃していなくて、isMoveInputがtrueなら(=WASDが押されていたら)歩き/走りへ切り替える
		else if (isMoveInput == true)
		{
			//isRunInputがtrueなら(=シフトキーも押されていたら)走り出しモーション、そうでなければ歩きモーション
			if (isRunInput == true)
			{
				RequestAnim(ANIMID_RUNSTART, ANIM_SPEED);
			}
			else
			{
				RequestLoopAnim(ANIMID_WALK, ANIM_SPEED);
			}
		}
		break;

	case ANIMID_WALK: //今は歩きモーション中
		if (isAttackTrigger == true)
		{
			StartAttack(1);
		}
		else if (isMoveInput == true)
		{
			//歩き中にシフトキーが追加で押されたら走り出しモーションへ切り替える
			if (isRunInput == true)
			{
				RequestAnim(ANIMID_RUNSTART, ANIM_SPEED);
			}
			else
			{
				RequestAnim(ANIMID_WALK, ANIM_SPEED);
			}
			//まだWASDは押されているのでそのまま歩き続ける(何もしない)
		}
		//isMoveInputがfalseなら(=もう何も押されていなければ)待機に戻る
		else
		{
			RequestLoopAnim(ANIMID_IDLE, ANIM_SPEED);
		}
		break;

	case ANIMID_RUN: //今は走りモーション中
		if (isAttackTrigger == true)
		{
			StartAttack(1);
		}
		else if (isMoveInput == true)
		{
			//走り中にシフトキーが離されたら歩きモーションへ戻す
			if (isRunInput == true)
			{
				RequestLoopAnim(ANIMID_RUN, ANIM_SPEED);
			}
			else
			{
				RequestLoopAnim(ANIMID_WALK, ANIM_SPEED);
			}
		}
		else
		{
			RequestLoopAnim(ANIMID_IDLE, ANIM_SPEED);
		}
		break;
	case ANIMID_RUNSTART: //今は走り出しモーション中
		//モーションを最後まで再生してから移行する
		if (m_animData.m_nowFrm >= m_animData.m_endFrm)
		{
			//シフトキーが押され続けていれば走り、離されていれば歩きへ
			if (isRunInput == true)
			{
				RequestLoopAnim(ANIMID_RUN, ANIM_SPEED);
			}
			else if (isMoveInput == true)
			{
				RequestLoopAnim(ANIMID_WALK, ANIM_SPEED);
			}
			//WASDが離されていたら待機に戻る
			else
			{
				RequestLoopAnim(ANIMID_IDLE, ANIM_SPEED);
			}
		}
		break;

	case ANIMID_JUMSTART: //今はジャンプ開始モーション中
		//m_nowFrmがm_endFrm以上になったら、上昇モーションへ切り替える
		if (m_animData.m_nowFrm >= m_animData.m_endFrm)
		{
			RequestLoopAnim(ANIMID_JUMPRISE, ANIM_SPEED);
		}
		break;

	case ANIMID_JUMPRISE: //今は上昇モーション中
		//isAttackTriggerがtrueなら空中攻撃を開始する
		if (isAttackTrigger == true)
		{
			StartJumpAttack(velocityY);
		}
		//isGroundedがfalseで、velocityY(上下速度)が0以下になったら、落下モーションへ
		else if (isGrounded == false && velocityY <= 0.0f)
		{
			RequestLoopAnim(ANIMID_JUMPFALL, ANIM_SPEED);
		}
		break;

	case ANIMID_JUMPFALL: //今は落下モーション中
		if (isAttackTrigger == true)
		{
			StartJumpAttack(velocityY);
		}
		//isGroundedがtrueになったら着地モーションへ
		else if (isGrounded == true)
		{
			RequestAnim(ANIMID_JUMPRAND, ANIM_SPEED);
		}
		break;

	case ANIMID_JUMPATTACK: //今は空中攻撃モーション中
		//着地しても中断せず、必ず最後まで再生する
		if (m_animData.m_nowFrm >= m_animData.m_endFrm)
		{
			//最後まで再生し終えた時点で、地上にいれば待機、まだ空中なら落下モーションへ
			if (isGrounded == true)
			{
				RequestLoopAnim(ANIMID_IDLE, ANIM_SPEED);
			}
			else
			{
				RequestLoopAnim(ANIMID_JUMPFALL, ANIM_SPEED);
			}
		}
		break;

	case ANIMID_JUMPRAND: //今は着地モーション中
		//着地モーションを最後まで再生し終えたら待機に戻る
		if (m_animData.m_nowFrm >= m_animData.m_endFrm)
		{
			RequestLoopAnim(ANIMID_IDLE, ANIM_SPEED);
		}
		break;

	case ANIMID_SKILL: //今はスキルモーション中
		//スキルモーションを最後まで再生し終えたら待機に戻る
		if (m_animData.m_nowFrm >= m_animData.m_endFrm)
		{
			RequestLoopAnim(ANIMID_IDLE, ANIM_SPEED);
		}
		break;
	case ANIMID_DAMAGE: //今は被弾モーション中
		//被弾モーションを最後まで再生し終えたら待機に戻る
		if (m_animData.m_nowFrm >= m_animData.m_endFrm)
		{
			RequestLoopAnim(ANIMID_IDLE, ANIM_SPEED);
		}
		break;
	case ANIMID_DAMAGE2: //今は被弾モーション大中
		//被弾モーション大を最後まで再生し終えたら待機に戻る
		if (m_animData.m_nowFrm >= m_animData.m_endFrm)
		{
			RequestLoopAnim(ANIMID_IDLE, ANIM_SPEED);
		}
		break;
	case ANIMID_ULT_CUTIN: //今は必殺技カットイン中
		//カットインを最後まで再生し終えたら後半の斬撃へ
		if (m_animData.m_nowFrm >= m_animData.m_endFrm)
		{
			StartUltAttack();
		}
		break;
	case ANIMID_ULT: //今は必殺技モーション中
		//必殺技モーションを最後まで再生し終えたら待機に戻る
		if (m_animData.m_nowFrm >= m_animData.m_endFrm)
		{
			RequestLoopAnim(ANIMID_IDLE, ANIM_SPEED);
		}
		break;
	case ANIMID_DEATH: //今は死亡モーション中
		//倒れたまま最終フレームで止めておく(待機に戻すのはリスポーン時のResetToIdle)
		break;

	case ANIMID_ATTACK1: //1〜3段目のどれかを攻撃中(3つとも同じ処理でまとめて扱う)
	case ANIMID_ATTACK2:
	case ANIMID_ATTACK3:
		//isAttackTriggerがtrueで、まだ3段目未満なら、
		//すぐには次の段へ切り替えず「次につなげたい」という予約だけしておく
		if (isAttackTrigger == true && m_comboStage < 3)
		{
			m_comboQueued = true;
		}

		//m_comboQueuedがtrueで、モーションがCOMBO_CHAIN_RATIOまで進んでいたら、次の段を開始する
		if (m_comboQueued == true && m_animData.m_nowFrm >= m_animData.m_endFrm * COMBO_CHAIN_RATIO)
		{
			StartAttack(m_comboStage + 1);
		}
		//予約が無いまま最後まで再生し終えたら、待機に戻る
		else if (m_animData.m_nowFrm >= m_animData.m_endFrm)
		{
			m_comboStage = 0;
			RequestLoopAnim(ANIMID_IDLE, ANIM_SPEED);
		}
		break;
	}
}

void MeleeCharacter::ResetToIdle()
{
	m_comboStage = 0;
	m_prevAttackInput = false;
	m_comboQueued = false;
	RequestLoopAnim(ANIMID_IDLE, ANIM_SPEED);
}

//地上の通常攻撃(1〜3段目)モーションを再生中かどうか
bool MeleeCharacter::IsGroundAttackMotion() const
{
	if (m_animData.m_index == ANIMID_ATTACK1)
	{
		return true;
	}
	if (m_animData.m_index == ANIMID_ATTACK2)
	{
		return true;
	}
	if (m_animData.m_index == ANIMID_ATTACK3)
	{
		return true;
	}
	return false;
}

//攻撃モーション(地上1〜3段目、空中攻撃)を再生中かどうか。刀を持たせるかどうかの判定にも使う
bool MeleeCharacter::IsAttackMotion() const
{
	if (IsGroundAttackMotion() == true)
	{
		return true;
	}
	if (m_animData.m_index == ANIMID_JUMPATTACK)
	{
		return true;
	}
	return false;
}

//攻撃モーション・スキル・必殺技のどれかを再生中かどうか
//trueの間はCharacterManager側でWASD移動を受け付けなくなる
bool MeleeCharacter::IsAttacking() const
{
	if (IsAttackMotion() == true)
	{
		return true;
	}
	if (m_animData.m_index == ANIMID_SKILL)
	{
		return true;
	}
	if (m_animData.m_index == ANIMID_ULT)
	{
		return true;
	}
	if (m_animData.m_index == ANIMID_ULT_CUTIN)
	{
		return true;
	}
	return false;
}

//必殺技中(カットインと斬撃の両方)かどうか
bool MeleeCharacter::IsUsingUlt() const
{
	if (m_animData.m_index == ANIMID_ULT_CUTIN)
	{
		return true;
	}
	if (m_animData.m_index == ANIMID_ULT)
	{
		return true;
	}
	return false;
}

//必殺技のカットイン中かどうか(カットイン用カメラに切り替える判定に使う)
bool MeleeCharacter::IsUltCutIn() const
{
	if (m_animData.m_index == ANIMID_ULT_CUTIN)
	{
		return true;
	}
	return false;
}

//前方に攻撃の当たり判定を出すべきモーション中かどうか
//通常攻撃1〜3段・ジャンプ攻撃・スキル・必殺技のどれかを再生中ならtrue(カットイン中は当てない)
bool MeleeCharacter::IsAttackActive() const
{
	if (IsUltCutIn() == true)
	{
		return false;
	}
	return IsAttacking();
}

//走り出し(=回避)モーション中かどうか
bool MeleeCharacter::IsDodging() const
{
	if (m_animData.m_index == ANIMID_RUNSTART)
	{
		return true;
	}
	return false;
}

//被弾モーション中かどうか
bool MeleeCharacter::IsDamageMotion() const
{
	if (m_animData.m_index == ANIMID_DAMAGE)
	{
		return true;
	}
	return false;
}

//被弾モーション大中かどうか
bool MeleeCharacter::IsDamage2Motion() const
{
	if (m_animData.m_index == ANIMID_DAMAGE2)
	{
		return true;
	}
	return false;
}

//死亡モーション中かどうか
bool MeleeCharacter::IsDeathMotion() const
{
	if (m_animData.m_index == ANIMID_DEATH)
	{
		return true;
	}
	return false;
}

//死亡モーションを最後まで再生し終えたか
bool MeleeCharacter::IsDeathFinished() const
{
	if (IsDeathMotion() == false)
	{
		return false;
	}
	if (m_animData.m_nowFrm >= m_animData.m_endFrm)
	{
		return true;
	}
	return false;
}

//ダメージが大きいかどうか
void MeleeCharacter::OnDamage(bool isBig) 
{
	m_comboStage = 0;
	m_comboQueued = false;
	if(isBig == false)
	{
		StartDamege();
	}
	else
	{
		StartDamege2();
	}
}

//モーション開始時に出したいエフェクトを取り出す(取り出すと要求は消える)
bool MeleeCharacter::PopEffectRequest(EffectManager::EffectId& id)
{
	if (m_effectRequest == -1)
	{
		return false;
	}
	id = (EffectManager::EffectId)m_effectRequest;
	m_effectRequest = -1;
	return true;
}

bool MeleeCharacter::PopAttackStart()
{
	if (m_attackStarted == true)
	{
		m_attackStarted = false;
		return true;
	}
	return false;
}

//カットイン中のカメラの位置と注視点を、モデル内のカメラ用ボーンから取得する
//@pos, target : 取得した座標を書き込む(戻り値がfalseのときは何も書き込まない)
//@return : true = 取得成功  false = カットイン中でない、またはボーンが見つからない
bool MeleeCharacter::GetCutInCamera(VECTOR& pos, VECTOR& target) const
{
	if (IsUltCutIn() == false || m_camPosIndex < 0 || m_camTargetIndex < 0)
	{
		return false;
	}
	//今のアニメの時間でのボーンのワールド座標を読む
	pos = MV1GetFramePosition(m_hndl, m_camPosIndex);
	target = MV1GetFramePosition(m_hndl, m_camTargetIndex);
	return true;
}

//カットインのアニメが今何フレーム目か(カットイン中でなければ-1)
float MeleeCharacter::GetCutInFrame() const
{
	if (IsUltCutIn() == false)
	{
		return -1.0f;
	}
	return m_animData.m_nowFrm;
}

//剣を持っている手(右手)のボーンの座標を取得する
bool MeleeCharacter::GetSwordPos(VECTOR& pos) const
{
	if (m_handFrameIndexR < 0)
	{
		return false;
	}
	pos = MV1GetFramePosition(m_hndl, m_handFrameIndexR);
	return true;
}

//必殺技の斬撃中に、カメラが追いかける位置(腰のボーン)を取得する
bool MeleeCharacter::GetUltAttackFocus(VECTOR& pos) const
{
	if (m_animData.m_index != ANIMID_ULT || m_hipsIndex < 0)
	{
		return false;
	}
	pos = MV1GetFramePosition(m_hndl, m_hipsIndex);
	return true;
}

float MeleeCharacter::GetAttackPower()const
{
	switch (m_animData.m_index)
	{
	case ANIMID_ATTACK1:
		return ATTACK1_POWER;
	case ANIMID_ATTACK2:
		return ATTACK2_POWER;
	case ANIMID_ATTACK3:
		return ATTACK3_POWER;
	case ANIMID_JUMPATTACK:
		return JUMPATTACK_POWER;
	case ANIMID_SKILL:
		return SKILL_POWER;
	case ANIMID_ULT:
		return ULT_POWER;
	}
	return 0;

}
//前方へ加速させる速度を返す。攻撃モーションの序盤の踏み込みと、走り出しモーション中の加速に使う
float MeleeCharacter::GetLungeSpeed() const
{
	//走り出しモーション中は、モーションが終わるまでずっと前方へ加速する
	if (m_animData.m_index == ANIMID_RUNSTART)
	{
		return RUNSTART_LUNGE_SPEED;
	}

	//空中攻撃では踏み込ませないので、地上の通常攻撃中でなければ0
	if (IsGroundAttackMotion() == false)
	{
		return 0.0f;
	}

	//攻撃モーションの最初のLUNGE_WINDOW_RATIOの間だけ踏み込む
	if (m_animData.m_nowFrm < m_animData.m_endFrm * LUNGE_WINDOW_RATIO)
	{
		return LUNGE_SPEED;
	}

	return 0.0f;
}

//刀の座標を手のボーンに合わせて更新する
//通常攻撃・スキル・必殺技は右手だけ、ジャンプ攻撃は両手に持たせる
void MeleeCharacter::UpdateWeapon()
{
	//攻撃・スキル・必殺技のどれでもなければ何もしない
	if (IsAttacking() == false)
	{
		return;
	}

	//刀のモデルサイズを調整する行列と、向き・刃の向きを直す回転行列を先に作っておく
	MATRIX scaleMatrix = MGetScale(VGet(WEAPON_SCALE, WEAPON_SCALE, WEAPON_SCALE));
	MATRIX rotMatrixX = MGetRotX(WEAPON_ROT_X);
	MATRIX rotMatrixY = MGetRotY(WEAPON_ROT_Y);
	MATRIX rotMatrixZ = MGetRotZ(WEAPON_ROT_Z);
	//サイズ調整 → X回転 → Y回転 → Z回転、の順で先に掛け合わせておく(手の位置・向きへの適用はこのあと)
	MATRIX adjustMatrix = MMult(MMult(MMult(scaleMatrix, rotMatrixX), rotMatrixY), rotMatrixZ);

	//必殺技中(カットイン・斬撃)は、Blenderと同じようにWeapon_Ultボーンに剣を置く
	//(歩きでは地面に刺さっていて、顔のアップでは顔の前を通るなど、手とは別に動くため)
	if (IsUsingUlt() == true && m_weaponUltIndex >= 0)
	{
		MATRIX weaponMatrix = MV1GetFrameLocalWorldMatrix(m_hndl, m_weaponUltIndex);
		MV1SetMatrix(m_weaponHndl, MMult(m_weaponUltAdjust, weaponMatrix));
		return;
	}

	//右手のボーンの今の姿勢(ワールド行列)を取得し、サイズ・向きを調整した上で刀のモデルに適用する
	if (m_handFrameIndexR != -1)
	{
		MATRIX handMatrixR = MV1GetFrameLocalWorldMatrix(m_hndl, m_handFrameIndexR);
		MV1SetMatrix(m_weaponHndl, MMult(adjustMatrix, handMatrixR));
	}

	//ジャンプ攻撃の間だけ、左手にも複製した刀を持たせる(左手は右手と鏡合わせなので別の補正を使う)
	if (m_animData.m_index == ANIMID_JUMPATTACK && m_handFrameIndexL != -1)
	{
		MATRIX rotMatrixXL = MGetRotX(WEAPON_ROT_X_L);
		MATRIX rotMatrixYL = MGetRotY(WEAPON_ROT_Y_L);
		MATRIX rotMatrixZL = MGetRotZ(WEAPON_ROT_Z_L);
		MATRIX adjustMatrixL = MMult(MMult(MMult(scaleMatrix, rotMatrixXL), rotMatrixYL), rotMatrixZL);

		MATRIX handMatrixL = MV1GetFrameLocalWorldMatrix(m_hndl, m_handFrameIndexL);
		MV1SetMatrix(m_weaponHndl2, MMult(adjustMatrixL, handMatrixL));
	}
}

//刀を描画する
void MeleeCharacter::DrawWeapon()
{
	if (IsAttacking() == false)
	{
		return;
	}

	if (m_handFrameIndexR != -1)
	{
		MV1DrawModel(m_weaponHndl);
	}

	if (m_animData.m_index == ANIMID_JUMPATTACK && m_handFrameIndexL != -1)
	{
		MV1DrawModel(m_weaponHndl2);
	}
}

