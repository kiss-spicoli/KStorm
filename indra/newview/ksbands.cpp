/**
 * @file ksbands.cpp
 * @author Kissmy Spicoli
 * @brief See ksbands.h.
 */

#include "llviewerprecompiledheaders.h"

#include "ksbands.h"

#include "asambientocclusion.h"
#include "asbackgroundisolate.h"
#include "kslocallightsort.h"
#include "ksmotionmode.h"
#include "llagent.h"
#include "llagentcamera.h"
#include "llglslshader.h"
#include "llglstates.h"
#include "llrender.h"
#include "llrendertarget.h"
#include "llshadermgr.h"
#include "llvertexbuffer.h"
#include "llviewercamera.h"
#include "llviewercontrol.h"
#include "pipeline.h"

extern bool gCubeSnapshot;
extern bool gSnapshot;

namespace
{
    LLGLSLShader sBandProgram;

    // Shader uniforms, see ksBandsF.glsl and ksBandPassF.glsl.
    const LLStaticHashedString sMidEdge("ks_band_mid_edge");
    const LLStaticHashedString sFarEdge("ks_band_far_edge");
    const LLStaticHashedString sSubject("ks_band_subject");
    const LLStaticHashedString sMidGain("ks_band_mid_gain");
    const LLStaticHashedString sFarGain("ks_band_far_gain");
    const LLStaticHashedString sSubjectGain("ks_band_subject_gain");
    const LLStaticHashedString sWaterGain("ks_band_water_gain");    // waterF.glsl only
    const LLStaticHashedString sWaterShow("ks_band_water_show");    // waterF.glsl only
    const LLStaticHashedString sShow("ks_band_show");
    const LLStaticHashedString sInvProj("ks_band_inv_proj");

    // Automatic edges against the square root of render distance; the outer edge is also
    // at least this share of it (1% and 10% at 1024 m).
    constexpr F32 AUTO_INNER_FACTOR = 0.32f;
    constexpr F32 AUTO_OUTER_FACTOR = 1.6f;
    constexpr F32 AUTO_OUTER_SHARE = 0.1f;
    // An edge blends from edge / ratio to edge * ratio. A hand-set outer edge keeps this distance
    // from the inner one, so the two blends do not overlap.
    constexpr F32 EDGE_BLEND_RATIO = 1.25f;
    constexpr F32 MIN_EDGE_SPACING = 1.6f;
    constexpr F32 MIN_INNER_EDGE = 0.1f;

    // Frames auto-exposure keeps metering before it can be held, so a session that starts with
    // bands on does not hold an exposure that was never measured.
    constexpr U32 METER_FRAMES = 120;

    bool isEnabled()
    {
        static LLCachedControl<bool> enabled(gSavedSettings, "KSBandsEnabled", false);
        return enabled;
    }

    // Why a user's own setting keeps the bands off, or nullptr: Motion mode, as bands are for
    // photos; My Lights' Background, which leaves nothing but the avatar to band; and the AO
    // comparison view, which must stay neutral.
    const char* pauseReason()
    {
        if (KSMotionMode::isOn())
        {
            return "Paused: Motion mode is on";
        }
        if (ASBackgroundIsolate::isActive())
        {
            return "Paused: My Lights Background is set";
        }
        if (ASAmbientOcclusion::debugWhiteEnabled())
        {
            return "Paused: White-material check is on";
        }
        return nullptr;
    }

    // Also off in probe captures and impostors, which would bake the bands in.
    bool isActive()
    {
        return isEnabled() && !gCubeSnapshot && !LLPipeline::sImpostorRender && !pauseReason();
    }

    // Gain of a band: exposure in EV times the tint, which the swatch holds in sRGB.
    LLColor3 bandGain(F32 exposure, const LLColor4& tint)
    {
        return linearColor3(tint) * powf(2.f, exposure);
    }

    bool getSubjectEye(LLVector3& out)
    {
        LLVector3 agent;
        if (!KSLocalLightSort::getSubject(agent))
        {
            if (gAgentCamera.getFocusOnAvatar())
            {
                return false;
            }
            agent = gAgent.getPosAgentFromGlobal(gAgentCamera.getFocusGlobal());
        }
        // Per bind, so aperture depth of field samples, which move the camera, stay correct.
        const glm::vec3 eye = mul_mat4_vec3(get_current_modelview(), glm::vec3(agent));
        out.set(eye.x, eye.y, eye.z);
        return true;
    }

    void drawPass(LLRenderTarget& depth_target, LLVertexBuffer& screen_triangle, bool show)
    {
        sBandProgram.bind();
        KSBands::bindUniforms(sBandProgram);
        sBandProgram.uniform1i(sShow, show ? 1 : 0);
        const glm::mat4 inv_proj = glm::inverse(get_current_projection());
        sBandProgram.uniformMatrix4fv(sInvProj, 1, GL_FALSE, glm::value_ptr(inv_proj));
        sBandProgram.bindTexture(LLShaderMgr::DEFERRED_DEPTH, &depth_target, true, LLTexUnit::TFO_POINT);

        screen_triangle.setBuffer();
        screen_triangle.drawArrays(LLRender::TRIANGLES, 0, 3);

        sBandProgram.unbindTexture(LLShaderMgr::DEFERRED_DEPTH);
        sBandProgram.unbind();
    }
}

void KSBands::registerShader(std::vector<LLGLSLShader*>& shaders)
{
    shaders.push_back(&sBandProgram);
}

bool KSBands::createShader(S32 shader_level)
{
    sBandProgram.mName = "KStorm Distance Bands Shader";
    sBandProgram.mShaderFiles.clear();
    sBandProgram.clearPermutations();
    sBandProgram.mFeatures.isDeferred = true;
    sBandProgram.mShaderFiles.emplace_back("deferred/postDeferredNoTCV.glsl", GL_VERTEX_SHADER);
    sBandProgram.mShaderFiles.emplace_back("deferred/ksBandPassF.glsl", GL_FRAGMENT_SHADER);
    sBandProgram.mShaderFiles.emplace_back("deferred/ksBandsF.glsl", GL_FRAGMENT_SHADER);
    sBandProgram.mShaderLevel = shader_level;
    return sBandProgram.createShader();
}

void KSBands::unloadShader()
{
    sBandProgram.unload();
}

void KSBands::render(LLRenderTarget& depth_target, LLVertexBuffer& screen_triangle)
{
    if (!isActive() || !sBandProgram.isComplete())
    {
        return;
    }

    LLGLDepthTest depth(GL_FALSE, GL_FALSE);
    LLGLEnable blend(GL_BLEND);
    gGL.setSceneBlendType(LLRender::BT_MULT);
    // mRT->screen alpha is the glow accumulator, not part of the band.
    gGL.setColorMask(true, false);

    drawPass(depth_target, screen_triangle, false);

    gGL.setColorMask(true, true);
    gGL.setSceneBlendType(LLRender::BT_ALPHA);
}

void KSBands::renderShow(LLRenderTarget& depth_target, LLVertexBuffer& screen_triangle)
{
    static LLCachedControl<bool> show(gSavedSettings, "KSBandsShow", false);
    if (!show || gSnapshot || !isActive() || !sBandProgram.isComplete())
    {
        return;
    }

    LLGLDepthTest depth(GL_FALSE, GL_FALSE);
    LLGLEnable blend(GL_BLEND);
    gGL.setSceneBlendType(LLRender::BT_ALPHA);
    gGL.setColorMask(true, false);

    drawPass(depth_target, screen_triangle, true);

    gGL.setColorMask(true, true);
}

void KSBands::bindUniforms(LLGLSLShader& shader)
{
    // Neutral values: gain 1, no subject. The edges only have to stay apart for smoothstep().
    F32 inner = 1.f;
    F32 outer = 2.f;
    LLColor3 mid_gain(1.f, 1.f, 1.f);
    LLColor3 far_gain(1.f, 1.f, 1.f);
    LLColor3 subject_gain(1.f, 1.f, 1.f);
    LLVector3 water_gain(1.f, 1.f, 1.f);    // Near, Mid, Far
    bool water_show = false;
    LLVector4 subject(0.f, 0.f, 0.f, 0.f);

    if (isActive())
    {
        static LLCachedControl<F32> mid_exposure(gSavedSettings, "KSBandsMidExposure", 0.f);
        static LLCachedControl<LLColor4> mid_tint(gSavedSettings, "KSBandsMidTint", LLColor4::white);
        static LLCachedControl<F32> far_exposure(gSavedSettings, "KSBandsFarExposure", 0.f);
        static LLCachedControl<LLColor4> far_tint(gSavedSettings, "KSBandsFarTint", LLColor4::white);
        static LLCachedControl<bool> subject_link(gSavedSettings, "KSBandsSubjectLinkMid", true);
        static LLCachedControl<F32> subject_exposure(gSavedSettings, "KSBandsSubjectExposure", 0.f);
        static LLCachedControl<LLColor4> subject_tint(gSavedSettings, "KSBandsSubjectTint", LLColor4::white);
        static LLCachedControl<F32> subject_radius(gSavedSettings, "KSBandsSubjectRadius", 1.25f);
        static LLCachedControl<F32> water_near(gSavedSettings, "KSBandsWaterNearExposure", 0.f);
        static LLCachedControl<F32> water_mid(gSavedSettings, "KSBandsWaterMidExposure", 0.f);
        static LLCachedControl<F32> water_far(gSavedSettings, "KSBandsWaterFarExposure", 0.f);

        getEdges(inner, outer);
        mid_gain = bandGain(mid_exposure, mid_tint);
        far_gain = bandGain(far_exposure, far_tint);
        subject_gain = subject_link ? mid_gain : bandGain(subject_exposure, subject_tint);
        water_gain.set(powf(2.f, water_near), powf(2.f, water_mid), powf(2.f, water_far));
        // The Show bands overlay cannot tell water from what lies under it, so water marks itself.
        static LLCachedControl<bool> show(gSavedSettings, "KSBandsShow", false);
        water_show = show && !gSnapshot;

        LLVector3 subject_eye;
        if (subject_radius > 0.f && getSubjectEye(subject_eye))
        {
            subject.set(subject_eye.mV[VX], subject_eye.mV[VY], subject_eye.mV[VZ], subject_radius);
        }
    }

    shader.uniform2f(sMidEdge, inner / EDGE_BLEND_RATIO, inner * EDGE_BLEND_RATIO);
    shader.uniform2f(sFarEdge, outer / EDGE_BLEND_RATIO, outer * EDGE_BLEND_RATIO);
    shader.uniform4fv(sSubject, 1, subject.mV);
    shader.uniform3fv(sMidGain, 1, mid_gain.mV);
    shader.uniform3fv(sFarGain, 1, far_gain.mV);
    shader.uniform3fv(sSubjectGain, 1, subject_gain.mV);
    shader.uniform3fv(sWaterGain, 1, water_gain.mV);
    shader.uniform1i(sWaterShow, water_show ? 1 : 0);
}

bool KSBands::holdExposure()
{
    static LLCachedControl<bool> dynamic_exposure(gSavedSettings, "RenderDynamicExposureEnabled", true);
    static U32 metered_frames = 0;
    if (metered_frames < METER_FRAMES)
    {
        ++metered_frames;
        return false;
    }
    return dynamic_exposure && isActive();
}

std::string KSBands::pausedText()
{
    const char* reason = isEnabled() ? pauseReason() : nullptr;
    return reason ? reason : "";
}

void KSBands::getEdges(F32& inner, F32& outer)
{
    static LLCachedControl<bool> manual(gSavedSettings, "KSBandsManualEdges", false);
    if (manual)
    {
        static LLCachedControl<F32> manual_inner(gSavedSettings, "KSBandsInnerEdge", 2.5f);
        static LLCachedControl<F32> manual_outer(gSavedSettings, "KSBandsOuterEdge", 12.5f);
        inner = llmax((F32)manual_inner, MIN_INNER_EDGE);
        outer = llmax((F32)manual_outer, inner * MIN_EDGE_SPACING);
        return;
    }
    const F32 render_distance = llmax(LLViewerCamera::getInstance()->getFar(), 1.f);
    const F32 root = sqrtf(render_distance);
    inner = AUTO_INNER_FACTOR * root;
    outer = llmax(AUTO_OUTER_FACTOR * root, AUTO_OUTER_SHARE * render_distance);
}

void KSBands::holdManualEdges()
{
    static LLCachedControl<bool> manual(gSavedSettings, "KSBandsManualEdges", false);
    static LLCachedControl<F32> manual_outer(gSavedSettings, "KSBandsOuterEdge", 12.5f);
    if (!manual)
    {
        return;
    }
    F32 inner = 0.f;
    F32 outer = 0.f;
    getEdges(inner, outer);
    if (manual_outer < outer)
    {
        gSavedSettings.setF32("KSBandsOuterEdge", outer);
    }
}
