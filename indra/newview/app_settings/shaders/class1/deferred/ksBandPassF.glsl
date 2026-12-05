/**
 * @file ksBandPassF.glsl
 * @author Kissmy Spicoli
 * @brief Distance bands full-screen pass (ksbands.h). Writes each pixel's gain for a multiply
 *        blend before local lights, or with ks_band_show a color overlay of the bands.
 */

out vec4 frag_color;

uniform sampler2D depthMap;
uniform int ks_band_show;
// Set by KSBands, not left to gGL: the overlay runs when gGL no longer holds the scene projection.
uniform mat4 ks_band_inv_proj;

in vec2 vary_fragcoord;

void ksBandWeights(vec3 pos, float depth, out float mid_weight, out float far_weight, out float subject_weight);
vec3 ksBandGain(vec3 pos, float depth);

const vec3 MID_COLOR = vec3(1.0, 0.6, 0.1);
const vec3 FAR_COLOR = vec3(0.2, 0.5, 1.0);
const vec3 SUBJECT_COLOR = vec3(1.0, 0.2, 0.8);
const float SHOW_OPACITY = 0.4;

void main()
{
    float depth = texture(depthMap, vary_fragcoord).r;
    vec4 eye = ks_band_inv_proj * vec4(vary_fragcoord * 2.0 - 1.0, depth * 2.0 - 1.0, 1.0);
    vec3 pos = eye.xyz / eye.w;

    if (ks_band_show != 0)
    {
        float mid_weight;
        float far_weight;
        float subject_weight;
        ksBandWeights(pos, depth, mid_weight, far_weight, subject_weight);

        // Near stays clear: its opacity is 0.
        vec3 color = mix(mix(MID_COLOR, FAR_COLOR, far_weight), SUBJECT_COLOR, subject_weight);
        float opacity = max(max(mid_weight, far_weight), subject_weight);
        frag_color = vec4(color, SHOW_OPACITY * opacity);
        return;
    }

    frag_color = vec4(ksBandGain(pos, depth), 1.0);
}
