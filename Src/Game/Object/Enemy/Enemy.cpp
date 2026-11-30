#include<math.h>
#include"Enemy.h"
#include"../../System/SoundManager.h"
#include"../../System/ModelUtil.h"
static const VECTOR VEC_ZERO{ 0.0f,0.0f,0.0f };
static const float MOVE_RANGE = 300.0f;		//移動可能範囲(プレイヤーのMOVE_RANGE_X / MOVE_RANGE_Zと同じ)
static const float ENEMY_RAD = 5.0f;		//当たり判定の値
static const int ENEMY_MAX_HP = 50;			//最大HP
static const int ENEMY_ATTACK_POWER = 10;	//攻撃力
static const float ENEMY_SCALE = 0.08f;		//Golemモデルの表示倍率(見た目が大きすぎ/小さすぎる場合はここを調整)
static const float ANIM_SPEED = 0.3f;		//アニメーション再生速度
static const int INVINCIBLE_TIME = 30;      //被弾後の無敵時間(フレーム数。60=約1秒)
static const int HIT_FLASH_TIME = 8;        //被弾してから赤く光らせるフレーム数
//ランダム移動の調整用パラメータ
static const float ENEMY_MOVE_SPEED = 0.2f;	//1フレームあたりの移動量
static const int   DIR_CHANGE_MIN = 30;		//方向転換するまでの最短フレーム数
static const int   DIR_CHANGE_MAX = 90;		//方向転換するまでの最長フレーム数

//プレイヤーの追跡・攻撃の調整用パラメータ
static const float DETECT_RANGE = 100.0f;	//この距離より近づくとプレイヤーを追いかける
static const float ATTACK_RANGE = 15.0f;	//この距離より近づくと攻撃する(攻撃判定の球が届く距離に合わせる)
static const float CHASE_MOVE_SPEED = 0.3f;	//追いかけているときの1フレームあたりの移動量
static const float ROT_SPEED = 0.08f;		//1フレームで向き直れる最大角度(巨体なのでゆっくり)

//風の精霊関連
static const float PULL_STOP_DIST = 10.0f;	//この距離まで引っ張られる
static const int PULL_HOLD_TIME = 3.0f;     //「引き寄せが終わった後、元に戻るまでのフレーム数

static const int SHOCK_STUN_TIME = 45;

//攻撃の判定(ボスと同じ。攻撃モーションの振り下ろしの区間だけ、前方の球が当たる)
static const float ATTACK_HIT_DIST = 6.0f;		//敵の前方、攻撃判定(球)の中心までの距離
static const float ATTACK_HIT_RADIUS = 8.0f;	//攻撃判定(球)の半径
static const float ATTACK_HIT_START = 0.7f;		//判定が出始める位置(攻撃アニメの長さに対する割合)
static const float ATTACK_HIT_END = 1.0f;		//判定が終わる位置(同上。1.0より小さくする)
static const int ATTACK_COOLDOWN = 60;			//攻撃と攻撃の間隔(フレーム数)
//コンストラクタ
Enemy::Enemy() : m_changeDirCnt(0), m_state(Search),m_invincibleCnt(0),m_pullCnt(0),m_stunCnt(0),m_attackCoolCnt(0)
{
}

//デストラクタ
Enemy::~Enemy()
{
	Fin();
}

//初期化
void Enemy::Init()
{
	EnemyBase::Init();
	m_status.Init(ENEMY_MAX_HP, ENEMY_ATTACK_POWER);
	m_radius = ENEMY_RAD;
	m_scale = { ENEMY_SCALE, ENEMY_SCALE, ENEMY_SCALE };
	m_speed = VEC_ZERO;
	m_changeDirCnt = 0;
	m_isDying = false;
	m_state = Search;
	m_invincibleCnt = 0;
	m_pullCnt = 0;
	m_stunCnt = 0;
	m_attackCoolCnt = 0;
	m_isActive = false;		//最初は見えないように消しておく
}

//移動方向をランダムに選び直す(XZ平面)
void Enemy::RandomizeDirection()
{
	//0〜359度のランダムな角度
	float rad = (float)(GetRand(359)) * DX_PI_F / 180.0f;
	m_speed.x = cosf(rad) * ENEMY_MOVE_SPEED;
	m_speed.y = 0.0f;
	m_speed.z = sinf(rad) * ENEMY_MOVE_SPEED;

	//次の方向転換までのフレーム数をランダムで決める
	m_changeDirCnt = DIR_CHANGE_MIN + GetRand(DIR_CHANGE_MAX - DIR_CHANGE_MIN);
}

//moveDirの方向へ、m_rot.yを少しずつ回して向き直る(XZ平面)
void Enemy::TurnToward(const VECTOR& moveDir)
{
	float targetRot = atan2f(-moveDir.x, -moveDir.z);

	//現在の向きとの差分を-PI〜PIに収め、最短方向で回転させる
	float diff = targetRot - m_rot.y;
	while (diff > DX_PI_F)
	{
		diff -= DX_PI_F * 2.0f;
	}
	while (diff < -DX_PI_F)
	{
		diff += DX_PI_F * 2.0f;
	}

	//1フレームで回れる角度に上限をつける
	if (diff > ROT_SPEED)
	{
		diff = ROT_SPEED;
	}
	else if (diff < -ROT_SPEED)
	{
		diff = -ROT_SPEED;
	}

	m_rot.y += diff;
}

//プレイヤーを見失っているときのランダム徘徊
void Enemy::StepSearch()
{
	RequestLoopAnim(ANIM_WALK, ANIM_SPEED);

	//カウントを減らし、0になったらランダムで新しい方向を選ぶ
	m_changeDirCnt--;
	if (m_changeDirCnt <= 0)
	{
		RandomizeDirection();
	}
	TurnToward(m_speed);

	//現在の座標に速度を加算
	m_pos = VAdd(m_pos, m_speed);

	//範囲外に出たら消さずにフィールド内へ跳ね返す
	//左端より外に出たら左端に戻して、右向きに進ませる
	if (m_pos.x < -MOVE_RANGE)
	{
		m_pos.x = -MOVE_RANGE;
		m_speed.x = fabsf(m_speed.x);
	}
	//右端より外に出たら右端に戻して、左向きに進ませる
	if (m_pos.x > MOVE_RANGE)
	{
		m_pos.x = MOVE_RANGE;
		m_speed.x = -fabsf(m_speed.x);
	}
	//手前端より外に出たら手前端に戻して、奥向きに進ませる
	if (m_pos.z < -MOVE_RANGE)
	{
		m_pos.z = -MOVE_RANGE;
		m_speed.z = fabsf(m_speed.z);
	}
	//奥端より外に出たら奥端に戻して、手前向きに進ませる
	if (m_pos.z > MOVE_RANGE)
	{
		m_pos.z = MOVE_RANGE;
		m_speed.z = -fabsf(m_speed.z);
	}
}

//プレイヤーを追いかける
void Enemy::StepChase(const VECTOR& playerPos)
{
	RequestLoopAnim(ANIM_WALK, ANIM_SPEED);

	VECTOR toPlayer = VSub(playerPos, m_pos);
	toPlayer.y = 0.0f;
	VECTOR dir = VNorm(toPlayer);

	TurnToward(dir);
	m_pos = VAdd(m_pos, VScale(dir, CHASE_MOVE_SPEED));

	//次にプレイヤーを見失ったときに変な方向へ歩き出さないよう、進行方向を保存しておく
	m_speed = VScale(dir, ENEMY_MOVE_SPEED);
}

//プレイヤーを攻撃する
void Enemy::StepAttack(const VECTOR& playerPos)
{
	//攻撃モーションを再生中なら、最後まで再生し終えるまでそのまま見せる(向きも変えない)
	if (m_animData.m_index == ANIM_ATTACK && m_animData.m_nowFrm < m_animData.m_endFrm)
	{
		return;
	}

	VECTOR toPlayer = playerPos;
	toPlayer.y = 0.0f;
	VECTOR from = m_pos;
	from.y = 0.0f;

	//攻撃と攻撃の間はクールタイムを置く(攻撃アニメは最終フレームで止まったままになる)
	if (m_attackCoolCnt > 0)
	{
		m_attackCoolCnt--;
		TurnToward(VSub(toPlayer, from));
		return;
	}

	//クールタイムが明けたら、プレイヤーの方を向いて攻撃モーションを最初から再生する
	TurnToward(VSub(toPlayer, from));
	RequestAnim(ANIM_ATTACK, ANIM_SPEED);
	m_animData.m_nowFrm = 0.0f;		//同じアニメを再生中でも、最初からやり直す
	m_attackCoolCnt = ATTACK_COOLDOWN;
}

//ノックバック
void Enemy::StepKnockBack()
{
	m_pos = VAdd(m_pos, m_speed);
	m_speed = VScale(m_speed, 0.9f);
	//一定速度を下回るとノックバック終了
	if (VSquareSize(m_speed) < 0.01f)
	{
		//ひとまず追いかけるモードへ
		m_state = Chase;
		m_speed.x = m_speed.z = 0.0f;
	}
}

//ロード
void Enemy::Load(int origiinhndl)
{
	if (m_hndl == -1)
	{
		//モデルは複製する
		m_hndl = MV1DuplicateModel(origiinhndl);
		BrightenModelAmbient(m_hndl);
		//SetModelOutline(m_hndl, 1.0f, 0.0f, 0.0f);
	}
}

//毎フレーム計算する処理
void Enemy::Step(const VECTOR& playerPos)
{
	//フラグオフなら終了
	if (m_isActive == false)
	{
		return;
	}

	StepBase();

	//死亡モーション再生中は移動処理を行わず、再生が終わったら消す
	if (m_isDying == true)
	{
		if (m_animData.m_nowFrm >= m_animData.m_endFrm)
		{
			m_isActive = false;
			m_isDying = false;
		}
		return;
	}
	m_invincibleCnt--;
	if (m_state != KnockBack && m_state != Pulled && m_state != Stunned)
	{
		if (RollShockStun() == true)
		{
			m_state = Stunned;
			m_stunCnt = SHOCK_STUN_TIME;
		}
	}
	//プレイヤーとの距離で状態を決める
	float distToPlayer = VSize(VSub(playerPos, m_pos));
	if (m_state != KnockBack && m_state != Pulled && m_state != Stunned)
	{
		if (distToPlayer <= ATTACK_RANGE)
		{
			m_state = Attack;
		}
		else if (distToPlayer <= DETECT_RANGE)
		{
			m_state = Chase;
		}
		else
		{
			m_state = Search;
		}
	}
	switch (m_state)
	{
		case Search: StepSearch();          break;
		case Chase:  StepChase(playerPos);  break;
		case Attack: StepAttack(playerPos); break;
		case KnockBack: StepKnockBack(); break;
		case Pulled:
		{
			m_pullCnt--;
			if (m_pullCnt <= 0)
			{
				m_state = Chase;
			}
			break;
		}
		case Stunned:
		{
			m_stunCnt--;
			if (m_stunCnt <= 0)
			{
				m_state = Chase;
			}
			break;
		}
	}
}

//描画
void Enemy::Draw()
{
	if (m_isActive == false)
	{
		return;
	}

	//被弾直後(無敵時間の最初の数フレーム)だけ赤く染めて、攻撃が当たったことをわかりやすくする
	bool isFlash = false;
	if (m_invincibleCnt > INVINCIBLE_TIME - HIT_FLASH_TIME || m_flashCnt > 0)
	{
		isFlash = true;
	}

	if (isFlash == true)
	{
		MV1SetDifColorScale(m_hndl, GetColorF(1.0f, 0.3f, 0.3f, 1.0f));
	}
	else
	{
		MV1SetDifColorScale(m_hndl, GetElementColor());
	}
	MV1DrawModel(m_hndl);
	//他の描画に影響しないよう元の色に戻す
	MV1SetDifColorScale(m_hndl, GetColorF(1.0f, 1.0f, 1.0f, 1.0f));

	//攻撃判定の可視化(デバッグ):判定を出している間は攻撃判定の球をワイヤーフレームで表示する
	/*if (IsAttackActive() == true)
	{
		DrawSphere3D(GetAttackPos(), GetAttackRadius(), 16,
			GetColor(255, 80, 80), GetColor(0, 0, 0), FALSE);
	}*/
}

//ショット発射
bool Enemy::Request(const VECTOR& pos, const VECTOR& speed)
{
	//既に発射されていたら終了
	if (m_isActive == true)
	{
		return false;
	}

	m_pos = pos;
	m_speed = speed;
	m_isActive = true;
	ClearElement();

	//倒した敵の枠を再利用するので、HPや前回の状態を最初に戻す
	m_status.Init(ENEMY_MAX_HP, ENEMY_ATTACK_POWER);
	m_state = Search;
	m_isDying = false;
	m_invincibleCnt = 0;
	m_pullCnt = 0;
	m_stunCnt = 0;
	m_attackCoolCnt = 0;
	m_flashCnt = 0;
	m_shockCnt = 0;
	//すぐにランダムな方向へ動き出す
	RandomizeDirection();

	return true;
}

void Enemy::HitCalc(const ObjectBase& other)
{
	//被弾後の無敵時間中はダメージを受けない
	if (m_invincibleCnt > 0)
	{
		return;
	}
	//死亡モーション再生中は追加のダメージ判定をしない
	if (m_isDying == true)
	{
		return;
	}

	m_status.AddDamage(other.GetAttackPower());
	m_invincibleCnt = INVINCIBLE_TIME;
	//ノックバック状態へ
	m_state = KnockBack;

	//自分とプレイヤーの攻撃位置から吹き飛ぶ方向を計算
	VECTOR backDir = VSub(m_pos,other.GetPos());
	backDir.y = 0.0f;		//高さは別途計算
	//いったん正規化して、吹き飛ぶ強さを決める
	backDir = VNorm(backDir);
	backDir = VScale(backDir, 1.5f);
	backDir.y = 0.0f;		//上に飛ぶ力は別で設定

	//計算結果を速度にセット
	m_speed = backDir;
	if (m_status.IsAlive() == false)
	{
		SoundManager::Play(SoundManager::SE_EXPLORE);
		RequestAnim(ANIM_DEATH, ANIM_SPEED);
		m_isDying = true;
		m_speed = VEC_ZERO;		//死亡モーション再生中は動きを止める
	}
}

void Enemy::OnDead()
{
	SoundManager::Play(SoundManager::SE_EXPLORE);
	RequestAnim(ANIM_DEATH, ANIM_SPEED);
}

void Enemy::Pull(const VECTOR& center, const float power)
{
	if (m_isActive == false || m_isDying == true)return;
	VECTOR toCenter = VSub(center, m_pos);
	toCenter.y = 0;
	float dist = VSize(toCenter);

	if (dist > PULL_STOP_DIST)
	{
		VECTOR dir = VNorm(toCenter);
		if (power < dist - PULL_STOP_DIST)
		{
			m_pos = VAdd(m_pos, VScale(dir, power));
		}
		else
		{
			m_pos = VAdd(m_pos, VScale(dir, dist- PULL_STOP_DIST));
		}
	}
	m_state = Pulled;
	m_pullCnt = PULL_HOLD_TIME;
}

bool Enemy::IsStunned()const
{
	if (m_state == Stunned)
	{
		return true;
	}
	return false;
}

//攻撃判定を出しているか
bool Enemy::IsAttackActive()const
{
	if (m_isActive == false || m_isDying == true)
	{
		return false;
	}
	//攻撃状態で、攻撃モーションを再生中でなければ判定は出さない(硬直・ノックバック・引き寄せ中は出ない)
	if (m_state != Attack || m_animData.m_index != ANIM_ATTACK)
	{
		return false;
	}

	//振りかぶりと振り終わりを除いた、振り下ろしの区間だけ判定を出す
	float startFrm = m_animData.m_endFrm * ATTACK_HIT_START;
	float endFrm = m_animData.m_endFrm * ATTACK_HIT_END;
	if (m_animData.m_nowFrm >= startFrm && m_animData.m_nowFrm <= endFrm)
	{
		return true;
	}
	return false;
}

//攻撃判定(球)の中心座標
VECTOR Enemy::GetAttackPos()const
{
	//敵の前方に置く(TurnTowardと同じ向きの取り方)
	VECTOR forward = { -sinf(m_rot.y), 0.0f, -cosf(m_rot.y) };
	VECTOR center = VAdd(m_pos, VScale(forward, ATTACK_HIT_DIST));
	center.y += m_radius;	//GetCollisionPosと同じく体の高さに合わせる
	return center;
}

//攻撃判定(球)の半径
float Enemy::GetAttackRadius()const
{
	return ATTACK_HIT_RADIUS;
}