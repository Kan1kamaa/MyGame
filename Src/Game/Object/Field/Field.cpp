#include"Field.h"
#include"../../System/ModelUtil.h"

//影の確認用:trueにすると、mv1ではなくfbxを直接読み込む
//(mv1への変換で法線が裏返ったり、高さが変わったりしていないかの確認。確認が終わったらfalse)
static const bool FIELD_TEST_LOAD_FBX = false;

//ロード
void Field::Load()
{
	if (m_hndl == -1)
	{
		if (FIELD_TEST_LOAD_FBX == true)
		{
			m_hndl = MV1LoadModel("Data/Models/Field/Field_grassland.fbx");
		}
		else
		{
			m_hndl = MV1LoadModel("Data/Models/Field/Field_grassland.mv1");
		}
		BrightenModelAmbient(m_hndl);
	}
}

//指定したXZ座標の地面の高さを返す(今は常に平面なので0.0f固定)
float Field::GetGroundHeight(float x, float z)
{
	return 0.0f;
}
