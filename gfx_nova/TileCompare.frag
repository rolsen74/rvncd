/* SPDX-License-Identifier: GPL-3.0-or-later */
#version 450

layout(binding = 0) uniform sampler2D currentSnapshot;
layout(binding = 1) uniform sampler2D previousSnapshot;
layout(location = 0) uniform ivec4 captureParams;
layout(origin_upper_left) in vec4 gl_FragCoord;
layout(location = 0) out vec4 flag;

// One fragment compares up to 8x8 source pixels inside a single tile.
// The target dimensions are ceil(captureSize / tileSize) * blocksPerTile.
void main()
{
	ivec2 captureSize = ivec2(captureParams.x, captureParams.y);
	int tileSize = captureParams.z;
	const int blockSize = 8;
	int blocksPerTile = (tileSize + blockSize - 1) / blockSize;
	ivec2 block = ivec2(gl_FragCoord.xy);
	ivec2 tile = block / blocksPerTile;
	ivec2 tileOrigin = tile * tileSize;
	ivec2 first = tileOrigin + (block - tile * blocksPerTile) * blockSize;
	ivec2 end = min(first + blockSize, min(tileOrigin + tileSize, captureSize));
	vec2 invSize = 1.0 / vec2(captureSize);

	flag = vec4(0.0);
	for (int y = first.y; y < end.y; ++y)
	{
		for (int x = first.x; x < end.x; ++x)
		{
			vec2 uv = (vec2(x, y) + 0.5) * invSize;
			if (any(notEqual(texture(currentSnapshot, uv),
			                 texture(previousSnapshot, uv))))
			{
				flag.r = 1.0;
				return;
			}
		}
	}
}
