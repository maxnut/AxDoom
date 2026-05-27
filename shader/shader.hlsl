#include "binding_helpers.hlsli"

#pragma pack_matrix(column_major)

cbuffer SceneConstants : register(b0, space1) {
    float4x4 view;
    float4x4 proj;
};

struct ObjectConstants {
    float4x4 model;
};

DECLARE_PUSH_CONSTANTS(ObjectConstants, g_obj, 1, 1);

void VSMain(
	float3 i_pos : POSITION,
    float2 i_uv : TEXCOORD0,
	out float4 o_pos : SV_Position,
	out float2 o_uv : TEXCOORD0
) {
    o_pos = mul(proj, mul(view, mul(g_obj.model, float4(i_pos, 1))));
    o_uv = i_uv;
}

Texture2D g_texture : register(t0);
SamplerState g_sampler : register(s0);

void PSMain(
	in float4 i_pos : SV_Position,
	in float2 i_uv : TEXCOORD0,
	out float4 o_col : SV_Target0
) {
    float4 tex = g_texture.Sample(g_sampler, i_uv);
    if (tex.a == 0) discard;

    o_col = tex;
}