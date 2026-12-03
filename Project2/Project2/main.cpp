#include <gl/glm/glm.hpp>
#include <gl/glm/ext.hpp>
#include <gl/glm/gtc/matrix_transform.hpp>
#include <GL/glew.h>
#include <GL/glfw3.h>
#include <iostream>
#include <fstream>
#include <string>
#include <time.h>
#include <cstring>
#include <cmath>

#include "buffer.cpp"
#include "mouse_move.h"
#include "player.h"
#include "ui.h"
#include "blocks.h"
#include "boss.h"
#include "skybox.h"
#include "music.h"

using namespace std;

#define FILE_NAME "cube.obj.txt"
#define TIME 0.02

//--- 사용자 정의 함수
void make_vertexShaders();
void make_fragmentShaders();
GLuint make_shaderProgram();
GLvoid drawScene();
void InitBuffer(const char* shapePath);

//--- 필요한 변수 선언
GLint width = 1280, height = 960;
GLuint shaderProgramID;
GLuint vertexShader;
GLuint fragmentShader;

Player player;
int dir_f, dir_s;
bool keyW = false, keyS = false, keyA = false, keyD = false;
bool keyShift = false;

SwordBoss boss;

enum GameMode { MODE_TITLE, MODE_HELP, MODE_PLAY, MODE_END };
GameMode gameMode = MODE_TITLE; // 현재 게임 모드 / 시작시 TITLE 이어야 하나, 개발 편의상 PLAY로 시작
bool pendingStart = false;
bool pendingHelp = false;    // TITLE -> HELP (조작 안내) 요청
float helpTimer = 0.0f;       // HELP 진입 후 경과 시간 (키 입력 무시 구간)
const float HELP_MIN_TIME = 1.0f;   // 안내 화면 최소 표시 시간   // TITLE, END	-> PLAY 요청
bool pendingTitle = false;   // END, PLAY	-> TITLE 요청
bool pendingGameOver = false; // PLAY -> END 요청
float fadeAlpha = 0.0f;        // 모드 전환 페이드 (1 = 검은 화면)
const float FADE_SPEED = 2.0f; // 초당 알파 감소 (0.5초에 완전 투명)

//--- 스킬 (시간 정지 + 범위 공격)
bool  skillRequested = false;

GLuint VAO_l, VBO_lD, VBO_lC, VBO_lN;
float lData[] = {
100.0f, -1.0f, 100.0f,
100.0f, -1.0f, -100.0f,
-100.0f, -1.0f, 100.0f,

100.0f, -1.0f, -100.0f,
-100.0f, -1.0f, -100.0f,
-100.0f, -1.0f, 100.0f
};
float lCr[] = {
0.0f, 0.8f, 0.0f,
0.0f, 0.8f, 0.0f,
0.0f, 0.8f, 0.0f,

0.0f, 0.8f, 0.0f,
0.0f, 0.8f, 0.0f,
0.0f, 0.8f, 0.0f
};
float lNrm[] = {
	0.0f, 1.0f, 0.0f,
	0.0f, 1.0f, 0.0f,
	0.0f, 1.0f, 0.0f,
	0.0f, 1.0f, 0.0f,
	0.0f, 1.0f, 0.0f,
	0.0f, 1.0f, 0.0f
};
int lCnt = 18;

GLuint VAO_o, VBO_oD, VBO_oC, VBO_oN;

//변환 행렬 제작
glm::mat4 centerMat(1.0f);
//--- 크기별 파트 표로 대체됨 (sizePlayer 제거)

float crR[3] = { 0.9f, 0.0f, 0.0f }, crG[3] = { 0.0f,0.9f,0.0f }, crB[3] = { 0.0f, 0.0f, 0.9f },
crC[3] = { 0.0f, 0.9f, 0.9f }, crY[3] = { 0.9f, 0.9f, 0.0f }, crM[3] = { 0.9f, 0.0f, 0.9f },
crLg[3] = { 0.7f, 0.7f, 0.7f }, crDg[3] = { 0.3f, 0.3f, 0.3f }, crDDg[3] = { 0.2f, 0.2f, 0.2f },
crBl[3] = { 0.0f, 0.0f, 0.0f };

int mx, my;
int clicked;

glm::vec3 lightPos(50.0f, 50.0f, 50.0f);

// 투영 행렬 제작
glm::mat4 projection = glm::perspective(
	glm::radians(45.0f),                        // fovy
	(float)width / (float)height,               // aspect
	0.1f, 100.0f);                              // n, f

glm::mat4 orthoProj = glm::ortho(
	-8.0f, 8.0f,
	-8.0f, 8.0f,
	0.1f, 100.0f);

glm::mat4 view = glm::mat4(1.0f);

//--- 파일에서 셰이더 코드 읽어오기
string filetobuf(const char* file)
{
	ifstream shaderFile(file);
	if (!shaderFile.is_open())
	{
		return "";
	}
	string source((istreambuf_iterator<char>(shaderFile)), istreambuf_iterator<char>());
	shaderFile.close();
	return source;
}


// 입력 처리 / 콜백
void KeyCallback(GLFWwindow* window, int key, int scancode, int action, int mods) {
	//WASD - 이동
	if (key == GLFW_KEY_W) keyW = (action != GLFW_RELEASE);
	if (key == GLFW_KEY_S) keyS = (action != GLFW_RELEASE);
	if (key == GLFW_KEY_A) keyA = (action != GLFW_RELEASE);
	if (key == GLFW_KEY_D) keyD = (action != GLFW_RELEASE);
	//SHIFT - 달리기
	if (key == GLFW_KEY_LEFT_SHIFT) keyShift = (action != GLFW_RELEASE);

	if (gameMode == MODE_TITLE) {
		//ESC - 종료
		if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS) glfwSetWindowShouldClose(window, GLFW_TRUE);
		//ENTER / SPACE - 게임 시작
		if ((key == GLFW_KEY_ENTER || key == GLFW_KEY_SPACE) && action == GLFW_PRESS) pendingHelp = true;
	}
	if (gameMode == MODE_PLAY) {
		//SPACE - 점프
		if (key == GLFW_KEY_SPACE && action == GLFW_PRESS) {
			player.Jump();
		}
		//Q - 스킬
		if (key == GLFW_KEY_Q && action == GLFW_PRESS) {
			skillRequested = true;
		}
		//P - 마나 최대 회복
		if (key == GLFW_KEY_P && action == GLFW_PRESS) {
			player.ManaFull();
		}
		//ESC - TITLE 화면
		if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS) pendingTitle = true;
	}
	if (gameMode == MODE_HELP) {
		//ENTER / SPACE - 게임 시작 (안내 화면을 1초 본 뒤에만 입력 받음)
		if (helpTimer < HELP_MIN_TIME) return;
		if ((key == GLFW_KEY_ENTER || key == GLFW_KEY_SPACE) && action == GLFW_PRESS) pendingStart = true;
	}
	if (gameMode == MODE_END) {
		//R - 게임 재시작
		if (key == GLFW_KEY_R && action == GLFW_PRESS) pendingStart = true;
		//ENTER / ESC - TITLE 화면
		if ((key == GLFW_KEY_ENTER || key == GLFW_KEY_ESCAPE) && action == GLFW_PRESS) pendingTitle = true;
	}
	
}

void MouseButtonCallback(GLFWwindow* window, int button, int action, int mods) {
	//--- UI 버튼 클릭 (마우스 좌클릭)
	if (button == GLFW_MOUSE_BUTTON_LEFT && action == GLFW_PRESS) {
		double px = 0.0, py = 0.0;
		glfwGetCursorPos(window, &px, &py);

		// 창 좌표 -> 프레임버퍼(UI) 좌표 보정 (DPI 스케일 차이 대비)
		int winW = 0, winH = 0;
		glfwGetWindowSize(window, &winW, &winH);
		if (winW > 0 && winH > 0) {
			px = px * (double)width / (double)winW;
			py = py * (double)height / (double)winH;
		}

		if (gameMode == MODE_TITLE) {
			pendingHelp = true;              // 타이틀: 아무 곳이나 클릭 -> 조작 안내
		}
		else if (gameMode == MODE_END) {
			// retry 버튼 영역 (DrawEndScreen과 같은 좌표)
			double rx = ((double)width - 512.0) * 0.5;
			double ry = 700.0;
			if (px >= rx && px <= rx + 512.0 && py >= ry && py <= ry + 128.0) {
				pendingStart = true;        // 엔드: retry 클릭 -> 게임 시작
			}
		}
	}


	if (button == GLFW_MOUSE_BUTTON_LEFT)
	{
		double x, y;
		glfwGetCursorPos(window, &x, &y);
		x -= width / 2;
		y = -y + height / 2;
		x /= width / 2;
		y /= height / 2;

		mx = x;
		my = y;
		if (action == GLFW_PRESS) {
			clicked = 1;
		}
		if (action == GLFW_RELEASE) {
			clicked = 0;
		}
	}

}

//--- 창/프레임버퍼 크기 변경 콜백
void ResizeCallback(GLFWwindow* window, int w, int h)
{
	if (w <= 0 || h <= 0) return;   // 최소화 상태는 무시

	width = w;
	height = h;
	glViewport(0, 0, w, h);

	//--- 원근 투영의 화면 비율 갱신
	projection = glm::perspective(
		glm::radians(45.0f),
		(float)width / (float)height,
		0.1f, 100.0f);
}

//--- 스킬: 카메라 공전 (정지 1초 동안 플레이어 주위 한 바퀴)
glm::mat4 SkillCamera(const glm::vec3& playerPos, float progress01)
{
	float ang = progress01 * 6.2831853f;
	const float RADIUS = 8.0f;   // mouse_move.cpp EYE_BACK과 동일
	const float HEIGHT = 3.5f;   // mouse_move.cpp EYE_UP과 동일
	glm::vec3 eye = playerPos + glm::vec3(sinf(ang) * RADIUS, HEIGHT, cosf(ang) * RADIUS);
	glm::vec3 target = playerPos + glm::vec3(0.0f, 0.2f, 0.0f);   // TARGET_UP
	return glm::lookAt(eye, target, glm::vec3(0.0f, 1.0f, 0.0f));
}
void ResetGame() {
	player.Reset();
	ResetMouseMove();
	InitBlocks(50);
	keyW = keyS = keyA = keyD = false;
	dir_f = dir_s = 0;
	clicked = 0;
	boss.Reset();
	skillRequested = false;
}

//--- 메인 함수
int main(int argc, char** argv)
{
	srand((unsigned int)time(NULL));

	//--- 도형 데이터 파일 경로 (인자로 받거나 콘솔 입력)
	string shapeFile;
	if (argc > 1) shapeFile = argv[1];
	else {
		shapeFile = FILE_NAME;
	}
	if (shapeFile.empty()) {
		cerr << "ERROR: 도형 데이터 파일이 지정되지 않음\n";
		return -1;
	}

	//--- GLFW 초기화
	if (!glfwInit())
		return -1;
	//--- OpenGL 버전 및 프로파일 설정
	glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
	glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
	glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
	//--- 윈도우 생성
	GLFWwindow* window =
		glfwCreateWindow(width, height, "OpenGL Window", nullptr, nullptr);
	if (!window)
	{
		glfwTerminate();
		return -1;
	}
	//--- 생성한 윈도우의 OpenGL Context를 현재 Context로 설정
	glfwMakeContextCurrent(window);
	//--- GLEW 초기화
	glewExperimental = GL_TRUE;
	if (glewInit() != GLEW_OK)
	{
		glfwDestroyWindow(window);
		glfwTerminate();
		return -1;
	}
	//--- 셰이더 읽어와서 셰이더 프로그램 만들기
	make_vertexShaders();
	make_fragmentShaders();
	shaderProgramID = make_shaderProgram();

	//--- VAO와 VBO 객체 생성
	InitBuffer(shapeFile.c_str());
	InitUI();
	LoadSound();

	//--- 초기 프레임버퍼 크기로 뷰포트/투영 갱신
	glfwGetFramebufferSize(window, &width, &height);
	glViewport(0, 0, width, height);
	projection = glm::perspective(glm::radians(45.0f), (float)width / (float)height, 0.1f, 100.0f);

	//--- 랜덤 블럭 소환
	InitBlocks(50);
	InitSkybox();
	boss.Init(shaderProgramID);

	//--- 콜백 함수 등록
	glfwSetKeyCallback(window, KeyCallback);
	glfwSetMouseButtonCallback(window, MouseButtonCallback);
	glfwSetFramebufferSizeCallback(window, ResizeCallback);
	InitMouseMove(window);

	//--- 렌더링 루프
	PlayBGM();
	double prevTime = glfwGetTime();
	while (!glfwWindowShouldClose(window))
	{
		glfwPollEvents();
		UpdateBGM();
		if (gameMode == MODE_PLAY && !player.IsSkillFrozen()) {
			UpdateMouseMove(window);        // PLAY에서만 커서를 중앙에 고정
		}
		else if (gameMode == MODE_PLAY) {
			CenterCursor(window);           // 스킬 정지 중: 커서만 중앙 유지
		}
		else {
			ClearMouseMoveDelta();          // TITLE/HELP/END: 커서는 자유, 잔여 이동량은 버림
		}

		double now = glfwGetTime();
		float dt = (float)(now - prevTime);
		prevTime = now;
		if (dt > 0.1f) dt = 0.1f;

		if (fadeAlpha > 0.0f) {
			fadeAlpha -= FADE_SPEED * dt;
			if (fadeAlpha < 0.0f) fadeAlpha = 0.0f;
		}

		bool focused = glfwGetWindowAttrib(window, GLFW_FOCUSED) != 0;
		if (!focused) {              // 창이 포커스를 잃으면 눌린 키 해제
			keyW = keyS = keyA = keyD = false;
		}

		if (gameMode == MODE_HELP) {
			helpTimer += dt;   // 안내 화면 표시 경과 시간
		}

		if (gameMode == MODE_PLAY) {
			int dir_f = 0, dir_s = 0;
			if (focused) {
				dir_f = (keyW ? 1 : 0) - (keyS ? 1 : 0);
				dir_s = (keyD ? 1 : 0) - (keyA ? 1 : 0);
			}

			// 이동, 마나 등 업데이트
			player.moveSpeed = keyShift ? 6.0f : 3.0f;
			//--- 스킬: 정지 중에는 플레이어/보스 갱신 정지
			if (skillRequested) {
				skillRequested = false;
				player.UseSkill();          // 마나 가득 시 스킬 시작 (실패 시 무시)
			}

			if (!player.IsSkillFrozen()) {
				player.Update(dir_f, dir_s, GetMouseMoveYaw(), dt);

				float bossDamage = boss.Update(dt, player.x, player.y, player.z);
				if (bossDamage > 0.0f) player.TakeDamage(bossDamage);   // 보스 데미지 -> 플레이어
			}

			player.UpdateSkill(dt, boss);   // 스킬 진행 + 범위 공격

			if (boss.IsDead()) pendingGameOver = true;                   // 승리 조건
			if (player.health <= 0.0f) pendingGameOver = true;           // 패배 조건 (기존)
		}

		drawScene();

		FlushBlockRemovals();
		// 게임 오버, 타이틀에서 게임 모드로 이동
		if (pendingHelp) {
			gameMode = MODE_HELP;
			helpTimer = 0.0f;   // 입력 무시 구간 시작
			pendingHelp = false;
		}
		if (pendingStart) {
			ResetGame();
			gameMode = MODE_PLAY;
			fadeAlpha = 1.0f;
			pendingStart = false;
		}
		// 게임 모드에서 게임 오버로 이동
		if (pendingGameOver) {
			gameMode = MODE_END;
			fadeAlpha = 1.0f;
			pendingGameOver = false;
		}
		// 게임 모드, 게임 오버에서 타이틀로 이동
		if (pendingTitle) {
			gameMode = MODE_TITLE;
			fadeAlpha = 1.0f;
			pendingTitle = false;
		}

		glfwSwapBuffers(window);
	}
	glfwDestroyWindow(window);
	glfwTerminate();
	return 0;
}

//--- 버텍스 셰이더 객체 만들기
void make_vertexShaders()
{
	string vertexSource = filetobuf("vertex3.glsl");
	const char* source = vertexSource.c_str();
	vertexShader = glCreateShader(GL_VERTEX_SHADER);
	glShaderSource(vertexShader, 1, &source, NULL);
	glCompileShader(vertexShader);
	GLint result;
	GLchar errorLog[512];
	glGetShaderiv(vertexShader, GL_COMPILE_STATUS, &result);
	if (!result)
	{
		glGetShaderInfoLog(vertexShader, 512, NULL, errorLog);
		cerr << "ERROR: vertex shader 컴파일 실패\n" << errorLog << endl;
		return;
	}
}

//--- 프래그먼트 셰이더 객체 만들기
void make_fragmentShaders()
{
	string fragmentSource = filetobuf("fragment3.glsl");
	const char* source = fragmentSource.c_str();
	fragmentShader = glCreateShader(GL_FRAGMENT_SHADER);
	glShaderSource(fragmentShader, 1, &source, NULL);
	glCompileShader(fragmentShader);
	GLint result;
	GLchar errorLog[512];
	glGetShaderiv(fragmentShader, GL_COMPILE_STATUS, &result);
	if (!result)
	{
		glGetShaderInfoLog(fragmentShader, 512, NULL, errorLog);
		cerr << "ERROR: fragment shader 컴파일 실패\n" << errorLog << endl;
		return;
	}
}

//--- 셰이더 프로그램 만들고 셰이더 객체 링크하기
GLuint make_shaderProgram()
{
	GLint result;
	GLchar errorLog[512];
	GLuint shaderID = glCreateProgram();
	glAttachShader(shaderID, vertexShader);
	glAttachShader(shaderID, fragmentShader);
	glLinkProgram(shaderID);
	glDeleteShader(vertexShader);
	glDeleteShader(fragmentShader);
	glGetProgramiv(shaderID, GL_LINK_STATUS, &result);
	if (!result)
	{
		glGetProgramInfoLog(shaderID, 512, NULL, errorLog);
		cerr << "ERROR: shader program 연결 실패\n" << errorLog << endl;
		return 0;
	}
	glUseProgram(shaderID);

	return shaderID;
}

void InitBuffer(const char* shapePath)
{
	GLint pAttribute = glGetAttribLocation(shaderProgramID, "vPos");
	if (pAttribute == -1) { cerr << "ERROR: vPos attribute를 찾지 못함\n"; return; }
	GLint cAttribute = glGetAttribLocation(shaderProgramID, "vColor");
	if (cAttribute == -1) { cerr << "ERROR: vColor attribute를 찾지 못함\n"; return; }
	GLint nAttribute = glGetAttribLocation(shaderProgramID, "vNormal");
	if (nAttribute == -1) { cerr << "ERROR: vNormal attribute를 찾지 못함\n"; return; }

	if (!loadShape(shapePath)) return;
	buildTriangleData();

	uploadBuffer(VAO_o, VBO_oD, VBO_oC,
		g_triPos.data(), g_triPos.size(),
		g_triCol.data(), g_triCol.size(),
		pAttribute, cAttribute,
		&VBO_oN, g_triNrm.data(), g_triNrm.size(), nAttribute);

	uploadBuffer(VAO_l, VBO_lD, VBO_lC,
		lData, sizeof(lData) / sizeof(float),
		lCr, sizeof(lCr) / sizeof(float),
		pAttribute, cAttribute,
		&VBO_lN, lNrm, sizeof(lNrm) / sizeof(float), nAttribute);
}

//--- 출력 함수
GLvoid drawScene()
{	
	if (gameMode == MODE_PLAY) {
		if (player.IsSkillFrozen())
			view = SkillCamera(glm::vec3(player.x, player.y, player.z), player.GetSkillProgress());
		else
			view = GetMouseMoveView(glm::vec3(player.x, player.y, player.z));
	}

	//--- 배경색 설정
	glClearColor(1.0f, 1.0f, 1.0f, 1.0f);
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

	//--- 렌더링 파이프라인에 세이더 불러오기
	glUseProgram(shaderProgramID);

	//--- 변환 행렬 값을 버텍스 세이더로 보내기
	unsigned int transformLocation = glGetUniformLocation(shaderProgramID, "transform");
	GLint colorLocation = glGetUniformLocation(shaderProgramID, "overrideColor");

	// 조명 키기/끄기
	GLint isLightOn = glGetUniformLocation(shaderProgramID, "LightOn");
	glUniform1i(isLightOn, 1); // 0 - 끔 / 1 - 켬
	// 주변 조명
	GLint lightColorLocation = glGetUniformLocation(shaderProgramID, "lightColor");
	GLint ambientStrengthLocation = glGetUniformLocation(shaderProgramID, "ambientStrength");
	glUniform3f(lightColorLocation, 1.0f, 1.0f, 1.0f); // 빛 색상
	glUniform1f(ambientStrengthLocation, 0.3f); // 주변 강도
	// 산란 조명
	GLint lightPosLocation = glGetUniformLocation(shaderProgramID, "lightPos");
	GLint diffuseStrengthLocation = glGetUniformLocation(shaderProgramID, "diffuseStrength");
	GLint modelLocation = glGetUniformLocation(shaderProgramID, "model");
	GLint normalMatrixLocation = glGetUniformLocation(shaderProgramID, "normalMatrix");
	glUniform3f(lightPosLocation, lightPos.x, lightPos.y, lightPos.z); // 빛 위치
	glUniform1f(diffuseStrengthLocation, 0.5f); // 산란 강도
	// 거울 조명
	GLint viewPosLocation = glGetUniformLocation(shaderProgramID, "viewPos");
	GLint specularStrengthLocation = glGetUniformLocation(shaderProgramID, "specularStrength");
	GLint shininessLocation = glGetUniformLocation(shaderProgramID, "shininess");
	glm::vec3 viewPos = glm::vec3(glm::inverse(view)[3]);
	glUniform3fv(viewPosLocation, 1, glm::value_ptr(viewPos)); // 카메라 위치
	glUniform1f(specularStrengthLocation, 0.8f); // 거울 강도
	glUniform1f(shininessLocation, 32.0f); // 반사 세기 / 32, 64, 128

	glm::mat4 proj = projection;

	//--- 스카이박스 (플레이어를 따라다니는 큐브, 가장 먼저 그려 배경 역할)
	DrawSkybox(shaderProgramID, proj, view, glm::vec3(glm::inverse(view)[3]), 40.0f);

	glm::mat4 mvp;     // 도형
	glm::mat4 mvpAxis = proj * view * centerMat; // 축
	glm::mat4 model; // 빛 계산을 위한 모델 / 산란
	glm::mat3 normalMat; // 빛 계산을 위한 법선 행렬 / 산란

	glEnable(GL_CULL_FACE);
	//glCullFace(GL_BACK);
	//glFrontFace(GL_CCW);
	glEnable(GL_DEPTH_TEST);

	glUniform3f(colorLocation, 1.0f, 1.0f, 1.0f);

	// txt 단위 큐브
	{
		glBindVertexArray(VAO_o);

		player.Draw(shaderProgramID, proj, view);
	}

	// 바닥 넓은 평면
	{
		glBindVertexArray(VAO_l);
		model = centerMat;
		normalMat = glm::transpose(glm::inverse(glm::mat3(model)));
		glUniformMatrix4fv(modelLocation, 1, GL_FALSE, glm::value_ptr(model));
		glUniformMatrix3fv(normalMatrixLocation, 1, GL_FALSE, glm::value_ptr(normalMat));
		glUniformMatrix4fv(transformLocation, 1, GL_FALSE, glm::value_ptr(mvpAxis));
		glDrawArrays(GL_TRIANGLES, 0, lCnt);
	}

	//--- 랜덤 블럭 (바닥 위에 배치, 높이는 점프 높이 2배 이하)
	{
		glBindVertexArray(VAO_o);
		glUniform3f(colorLocation, 0.55f, 0.70f, 0.95f);   // 블럭용 파랑빛 틴트
		for (const Block& b : GetBlocks()) {
			model = glm::translate(glm::mat4(1.0f), glm::vec3(b.x, b.y, b.z))
				* glm::scale(glm::mat4(1.0f), glm::vec3(b.w, b.h, b.d));
			normalMat = glm::transpose(glm::inverse(glm::mat3(model)));
			mvp = proj * view * model;
			glUniformMatrix4fv(modelLocation, 1, GL_FALSE, glm::value_ptr(model));
			glUniformMatrix3fv(normalMatrixLocation, 1, GL_FALSE, glm::value_ptr(normalMat));
			glUniformMatrix4fv(transformLocation, 1, GL_FALSE, glm::value_ptr(mvp));
			glDrawArrays(GL_TRIANGLES, 0, 36);
		}
	}

	//--- 보스
	boss.Draw(shaderProgramID, proj, view);
	boss.DrawAttackArea(proj, view);

	glDisable(GL_DEPTH_TEST);
	glDisable(GL_CULL_FACE);
	switch (gameMode) {
	case MODE_HELP:
	DrawHowToPlay((float)width, (float)height);
	break;
		case MODE_TITLE: 
		DrawTitleScreen((float)width, (float)height);
		break;
	case MODE_PLAY:  
		DrawUI((float)width, (float)height, player.health, player.maxHealth, player.mana, player.maxMana); 
		DrawBossHP((float)width, (float)height, boss.health, boss.maxHealth);
		break;
	case MODE_END:   
		DrawEndScreen((float)width, (float)height, boss.IsDead());   // true=클리어 / false=패배
		break;
	}

	//--- 모드 전환 페이드 (UI 위에 덮어씀)
	if (fadeAlpha > 0.0f) {
		DrawFade((float)width, (float)height, fadeAlpha);
	}
}
