#version 310 es
/* SPDX-License-Identifier: GPL-3.0-or-later */

layout(location = 0) in vec2 pos;

void main()
{
	gl_Position = vec4(pos, 0.0, 1.0);
}
