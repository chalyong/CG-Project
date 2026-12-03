#pragma once

//--- HP / MP 등 2D 인터페이스(화면 고정 오버레이)
void InitUI();
void DrawUI(float screenW, float screenH,
	float health, float maxHealth,
	float mana, float maxMana);

//--- 오버레이 공용 도형
void DrawBox(float x, float y, float w, float h,
	float r, float g, float b, float a);

//--- 이미지(텍스처) 사각형 - texture는 OpenGL 텍스처 ID
void DrawImage(float x, float y, float w, float h, unsigned int texture);

//--- 모드별 화면
void DrawTitleScreen(float screenW, float screenH);

//--- 조작 안내 패널 (정사각 박스 알파 0.3 + 텍스트 이미지)
void DrawHowToPlay(float screenW, float screenH);
void DrawEndScreen(float screenW, float screenH, bool clear);

//--- 모드 전환 페이드 (검은 전면)
void DrawFade(float screenW, float screenH, float alpha);

//--- 보스 HP (화면 12시, 가로 80% + 위에 수치)
void DrawBossHP(float screenW, float screenH, float bossHealth, float bossMaxHealth);
