#pragma once
#include<DxLib.h>

//必殺技カットイン専用の背景(星空のドーム・床・足元の魔法陣・花畑)
//カットイン中だけ、フィールドと天球のかわりに表示する。
//マップはBlenderでキャラと同じ座標で作ってあるので、
//キャラのモデルと同じ行列で置けばキャラの足元にぴったり合う。
class CutInStage {
private:
	int m_hndl = -1;	//モデルのハンドル(-1=読み込めていない)

public:
	//ロード(mv1がまだ無いときは読み込まず、IsLoaded()がfalseになる)
	void Load();
	//読み込めているか(falseのときはカットイン中もフィールドを表示する)
	bool IsLoaded() const { return m_hndl != -1; }
	//更新
	//@charMatrix : キャラのモデルの行列(MV1GetMatrixで取ったもの)
	void Update(const MATRIX& charMatrix);
	//描画(星空や光る床は自分で光っている見た目なので、ライトの影響を受けないように描く)
	void Draw();
	//破棄
	void Fin();
};
