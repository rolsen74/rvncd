/* SPDX-License-Identifier: GPL-3.0-or-later */
#version 450

layout(binding = 0) uniform sampler2D blockFlags;
layout(location = 0) uniform ivec4 captureParams;
layout(origin_upper_left) in vec4 gl_FragCoord;
layout(location = 0) out vec4 flag;

// One fragment writes one tile flag. With an 8-bit UNORM render target
// and dithering disabled, the red channel reads back as byte 0 or 1.
void main()
{
	ivec2 captureSize = ivec2(captureParams.x, captureParams.y);
	int tileSize = captureParams.z;
	const int blockSize = 8;
	int blocksPerTile = (tileSize + blockSize - 1) / blockSize;
	ivec2 tileGrid = (captureSize + tileSize - 1) / tileSize;
	vec2 invBlockSize = 1.0 / vec2(tileGrid * blocksPerTile);
	ivec2 first = ivec2(gl_FragCoord.xy) * blocksPerTile;
	ivec2 end = first + blocksPerTile;

	flag = vec4(0.0);
	for (int y = first.y; y < end.y; ++y)
	{
		for (int x = first.x; x < end.x; ++x)
		{
			vec2 uv = (vec2(x, y) + 0.5) * invBlockSize;
			if (texture(blockFlags, uv).r != 0.0)
			{
				flag.r = 1.0 / 255.0;
				return;
			}
		}
	}
}
