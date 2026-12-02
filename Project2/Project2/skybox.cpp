#include "skybox.h"

#include <gl/glm/gtc/matrix_transform.hpp>
#include <gl/glm/gtc/type_ptr.hpp>

//--- stb_image 구현은 ui.cpp에 이미 정의되어 있으므로 여기서는 선언만 사용
#include "stb_image.h"

#include <fstream>
#include <iostream>
#include <iterator>
#include <string>

namespace {
	//--- 면 순서: +X(right) -X(left) +Y(top) -Y(bottom) +Z(front) -Z(back)
	const char* FACE_FILE[6] = {
		"Image/Skybox/Skybox_right.png",
		"Image/Skybox/Skybox_left.png",
		"Image/Skybox/Skybox_top.png",
		"Image/Skybox/Skybox_bottom.png",
		"Image/Skybox/Skybox_front.png",
		"Image/Skybox/Skybox_back.png"
	};

	GLuint skyboxProgram = 0;
	GLuint skyboxVAO = 0;
	GLuint skyboxVBO = 0;
	GLuint skyboxTex[6] = { 0, 0, 0, 0, 0, 0 };

	GLint uProjLoc = -1;
	GLint uViewLoc = -1;
	GLint uCenterLoc = -1;
	GLint uSizeLoc = -1;
	GLint uTexLoc = -1;

	//--- 각 면은 삼각형 2개 = 정점 6개로 구성 (이미지 1장을 정확히 1:1로 매핑)
	// 정점 순서: 좌하(u0,v1) → 우하(u1,v1) → 우상(u1,v0) → 좌상(u0,v0)
	struct FaceVertex {
		float px, py, pz;
		float u, v;
	};

	const FaceVertex FACE_VERTS[6][6] = {
		// +X (right): 법선 +X, u→+Z, v→-Y
		{
			{ 0.5f, -0.5f, -0.5f, 0.0f, 1.0f }, { 0.5f, -0.5f, 0.5f, 1.0f, 1.0f }, { 0.5f, 0.5f, 0.5f, 1.0f, 0.0f },
			{ 0.5f, -0.5f, -0.5f, 0.0f, 1.0f }, { 0.5f, 0.5f, 0.5f, 1.0f, 0.0f }, { 0.5f, 0.5f, -0.5f, 0.0f, 0.0f },
		},
		// -X (left): 법선 -X, u→-Z, v→-Y
		{
			{ -0.5f, -0.5f, 0.5f, 0.0f, 1.0f }, { -0.5f, -0.5f, -0.5f, 1.0f, 1.0f }, { -0.5f, 0.5f, -0.5f, 1.0f, 0.0f },
			{ -0.5f, -0.5f, 0.5f, 0.0f, 1.0f }, { -0.5f, 0.5f, -0.5f, 1.0f, 0.0f }, { -0.5f, 0.5f, 0.5f, 0.0f, 0.0f },
		},
		// +Y (top): 법선 +Y, u→+X, v→+Z
		{
			{ -0.5f, 0.5f, -0.5f, 0.0f, 1.0f }, { 0.5f, 0.5f, -0.5f, 1.0f, 1.0f }, { 0.5f, 0.5f, 0.5f, 1.0f, 0.0f },
			{ -0.5f, 0.5f, -0.5f, 0.0f, 1.0f }, { 0.5f, 0.5f, 0.5f, 1.0f, 0.0f }, { -0.5f, 0.5f, 0.5f, 0.0f, 0.0f },
		},
		// -Y (bottom): 법선 -Y, u→+X, v→-Z
		{
			{ -0.5f, -0.5f, 0.5f, 0.0f, 1.0f }, { 0.5f, -0.5f, 0.5f, 1.0f, 1.0f }, { 0.5f, -0.5f, -0.5f, 1.0f, 0.0f },
			{ -0.5f, -0.5f, 0.5f, 0.0f, 1.0f }, { 0.5f, -0.5f, -0.5f, 1.0f, 0.0f }, { -0.5f, -0.5f, -0.5f, 0.0f, 0.0f },
		},
		// +Z (front): 법선 +Z, u→+X, v→-Y
		{
			{ -0.5f, -0.5f, 0.5f, 0.0f, 1.0f }, { 0.5f, -0.5f, 0.5f, 1.0f, 1.0f }, { 0.5f, 0.5f, 0.5f, 1.0f, 0.0f },
			{ -0.5f, -0.5f, 0.5f, 0.0f, 1.0f }, { 0.5f, 0.5f, 0.5f, 1.0f, 0.0f }, { -0.5f, 0.5f, 0.5f, 0.0f, 0.0f },
		},
		// -Z (back): 법선 -Z, u→-X, v→-Y
		{
			{ 0.5f, -0.5f, -0.5f, 0.0f, 1.0f }, { -0.5f, -0.5f, -0.5f, 1.0f, 1.0f }, { -0.5f, 0.5f, -0.5f, 1.0f, 0.0f },
			{ 0.5f, -0.5f, -0.5f, 0.0f, 1.0f }, { -0.5f, 0.5f, -0.5f, 1.0f, 0.0f }, { 0.5f, 0.5f, -0.5f, 0.0f, 0.0f },
		},
	};

	std::string ReadShaderFile(const char* path)
	{
		std::ifstream file(path, std::ios::binary);
		if (!file.is_open()) {
			std::cerr << "ERROR: skybox shader file not found: " << path << "\n";
			return "";
		}
		return std::string((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
	}

	GLuint CompileShader(GLenum type, const char* src, const char* name)
	{
		GLuint shader = glCreateShader(type);
		glShaderSource(shader, 1, &src, NULL);
		glCompileShader(shader);

		GLint result = 0;
		glGetShaderiv(shader, GL_COMPILE_STATUS, &result);
		if (!result) {
			GLchar log[512];
			glGetShaderInfoLog(shader, 512, NULL, log);
			std::cerr << "ERROR: skybox shader compile failed (" << name << ")\n" << log << "\n";
			glDeleteShader(shader);
			return 0;
		}
		return shader;
	}

	GLuint LoadTexture(const char* path)
	{
		int iw = 0, ih = 0, channels = 0;
			unsigned char* data = stbi_load(path, &iw, &ih, &channels, 4);
		if (!data) {
			std::cerr << "ERROR: skybox image load failed: " << path << " (" << stbi_failure_reason() << ")\n";
			return 0;
		}

		GLuint tex = 0;
		glGenTextures(1, &tex);
		glBindTexture(GL_TEXTURE_2D, tex);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, iw, ih, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
		glBindTexture(GL_TEXTURE_2D, 0);

		stbi_image_free(data);
		return tex;
	}
}

void InitSkybox()
{
	std::string vsSrc = ReadShaderFile("skyboxVS.glsl");
	std::string fsSrc = ReadShaderFile("skyboxFS.glsl");
	if (vsSrc.empty() || fsSrc.empty()) return;

	GLuint vs = CompileShader(GL_VERTEX_SHADER, vsSrc.c_str(), "skyboxVS.glsl");
	GLuint fs = CompileShader(GL_FRAGMENT_SHADER, fsSrc.c_str(), "skyboxFS.glsl");
	if (vs == 0 || fs == 0) return;

	skyboxProgram = glCreateProgram();
	glAttachShader(skyboxProgram, vs);
	glAttachShader(skyboxProgram, fs);
	glLinkProgram(skyboxProgram);

	GLint linked = 0;
	glGetProgramiv(skyboxProgram, GL_LINK_STATUS, &linked);
	glDeleteShader(vs);
	glDeleteShader(fs);
	if (!linked) {
		GLchar log[512];
		glGetProgramInfoLog(skyboxProgram, 512, NULL, log);
		std::cerr << "ERROR: skybox program link failed\n" << log << "\n";
		glDeleteProgram(skyboxProgram);
		skyboxProgram = 0;
		return;
	}

	uProjLoc = glGetUniformLocation(skyboxProgram, "uProj");
	uViewLoc = glGetUniformLocation(skyboxProgram, "uView");
	uCenterLoc = glGetUniformLocation(skyboxProgram, "uCenter");
	uSizeLoc = glGetUniformLocation(skyboxProgram, "uSize");
	uTexLoc = glGetUniformLocation(skyboxProgram, "uTex");

	//--- 텍스처 6장 로드
	for (int i = 0; i < 6; ++i)
		skyboxTex[i] = LoadTexture(FACE_FILE[i]);

	//--- 24정점 (면당 4개) VBO
	float verts[6 * 6 * 5] = {};
	int k = 0;
	for (int f = 0; f < 6; ++f) {
		for (int v = 0; v < 6; ++v) {
			verts[k++] = FACE_VERTS[f][v].px;
			verts[k++] = FACE_VERTS[f][v].py;
			verts[k++] = FACE_VERTS[f][v].pz;
			verts[k++] = FACE_VERTS[f][v].u;
			verts[k++] = 1.0f - FACE_VERTS[f][v].v;   // 세로 반전 (OpenGL v축은 아래->위)
		}
	}

	glGenVertexArrays(1, &skyboxVAO);
	glGenBuffers(1, &skyboxVBO);
	glBindVertexArray(skyboxVAO);
	glBindBuffer(GL_ARRAY_BUFFER, skyboxVBO);
	glBufferData(GL_ARRAY_BUFFER, sizeof(verts), verts, GL_STATIC_DRAW);

	glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)0);
	glEnableVertexAttribArray(0);
	glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)(3 * sizeof(float)));
	glEnableVertexAttribArray(1);
	glBindVertexArray(0);
}

void DrawSkybox(GLuint program, const glm::mat4& proj, const glm::mat4& view,
	const glm::vec3& eyePos, float size)
{
	if (skyboxProgram == 0) return;

	//--- 3D 셰이더 uniform 이 덮어써지지 않도록 저장 후 복원
	GLint prevProgram = 0;
	glGetIntegerv(GL_CURRENT_PROGRAM, &prevProgram);

	glUseProgram(skyboxProgram);

	glUniformMatrix4fv(uProjLoc, 1, GL_FALSE, glm::value_ptr(proj));
	glUniformMatrix4fv(uViewLoc, 1, GL_FALSE, glm::value_ptr(view));
	glUniform3f(uCenterLoc, eyePos.x, eyePos.y, eyePos.z);   // 큐브 중심 = 카메라 위치
	glUniform1f(uSizeLoc, size);
	glUniform1i(uTexLoc, 0);

	glDepthMask(GL_FALSE);   // 깊이 기록 안 함 → 이후 3D 오브젝트가 항상 위
	glDisable(GL_CULL_FACE); // 안쪽에서 보일 수 있으므로 컬링 해제

	glBindVertexArray(skyboxVAO);
	for (int i = 0; i < 6; ++i) {
		if (skyboxTex[i] == 0) continue;
		glBindTexture(GL_TEXTURE_2D, skyboxTex[i]);
		glDrawArrays(GL_TRIANGLES, i * 6, 6);   // 면당 삼각형 2개
	}
	glBindVertexArray(0);

	glDepthMask(GL_TRUE);
	glEnable(GL_CULL_FACE);
	glUseProgram((GLuint)prevProgram);   // 3D 셰이더로 복원
}

void ShutdownSkybox()
{
	for (int i = 0; i < 6; ++i) {
		if (skyboxTex[i]) { glDeleteTextures(1, &skyboxTex[i]); skyboxTex[i] = 0; }
	}
	if (skyboxVBO) { glDeleteBuffers(1, &skyboxVBO); skyboxVBO = 0; }
	if (skyboxVAO) { glDeleteVertexArrays(1, &skyboxVAO); skyboxVAO = 0; }
	if (skyboxProgram) { glDeleteProgram(skyboxProgram); skyboxProgram = 0; }
}
