#version 330 core

layout(location = 0) in vec3 vPos;      // 큐브 정점 (±0.5)
layout(location = 1) in vec2 vFaceUV;   // 면별 UV (CPU에서 미리 계산)

uniform mat4 uProj;
uniform mat4 uView;
uniform vec3 uCenter;   // 큐브 중심 (플레이어 위치)
uniform float uSize;    // 큐브 한 변 길이

out vec2 vUV;

void main()
{
	vec3 world = uCenter + vPos * uSize;
	gl_Position = uProj * uView * vec4(world, 1.0);
	vUV = vFaceUV;
}
