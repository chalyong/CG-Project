#pragma once

#include <GL/glew.h>
#include <gl/glm/glm.hpp>

//--- 플레이어를 따라다니는 스카이박스 큐브 (하늘 텍스처 6장)
// 큐브 내부에 플레이어가 위치하며, 큐브 밖은 보이지 않게 되어 시야가 제한된다.
void InitSkybox();
void DrawSkybox(GLuint program, const glm::mat4& proj, const glm::mat4& view,
	const glm::vec3& eyePos, float size);
void ShutdownSkybox();
