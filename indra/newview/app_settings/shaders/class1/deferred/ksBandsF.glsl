/**
 * @file ksBandsF.glsl
 * @author Kissmy Spicoli
 * @brief Distance bands library (ksbands.h): how far a pixel belongs to Mid, Far and Subject,
 *        and the gain that follows. The base Look (gain 1) is what remains under the inner edge.
 */

uniform vec2 ks_band_mid_edge;      // inner edge blend, meters from the camera
uniform vec2 ks_band_far_edge;      // outer edge blend, meters from the camera
uniform vec4 ks_band_subject;       // xyz eye space, w radius in meters; w <= 0 means none
uniform vec3 ks_band_mid_gain;
uniform vec3 ks_band_far_gain;
uniform vec3 ks_band_subject_gain;

// pos is eye space, depth the depth buffer value (1.0 is sky, always Far).
void ksBandWeights(vec3 pos, float depth, out float mid_weight, out float far_weight, out float subject_weight)
{
    // Distance from the camera, not depth, so an edge does not bend with the view angle.
    float dist = length(pos);
    mid_weight = smoothstep(ks_band_mid_edge.x, ks_band_mid_edge.y, dist);
    far_weight = depth >= 1.0 ? 1.0 : smoothstep(ks_band_far_edge.x, ks_band_far_edge.y, dist);
    subject_weight = 0.0;
    if (ks_band_subject.w > 0.0)
    {
        float subject_dist = length(pos - ks_band_subject.xyz);
        subject_weight = 1.0 - smoothstep(ks_band_subject.w * 0.75, ks_band_subject.w * 1.25, subject_dist);
    }
}

vec3 ksBandGain(vec3 pos, float depth)
{
    float mid_weight;
    float far_weight;
    float subject_weight;
    ksBandWeights(pos, depth, mid_weight, far_weight, subject_weight);

    vec3 gain = mix(vec3(1.0), ks_band_mid_gain, mid_weight);
    gain = mix(gain, ks_band_far_gain, far_weight);
    return mix(gain, ks_band_subject_gain, subject_weight);
}
