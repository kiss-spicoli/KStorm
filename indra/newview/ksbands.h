/**
 * @file ksbands.h
 * @author Kissmy Spicoli
 * @brief Distance bands: different brightness and tint by distance from the camera, leaving
 *        My Lights as they are.
 *
 * render() multiplies what sun, ambient and sky wrote, after the soften pass and before the first
 * local light, so local lights add on top unchanged. The bands are Near (closer than the inner
 * edge, base Look), Mid, Far (past the outer edge, and the sky) and Subject (a sphere around
 * the Alt-click target, or else the camera focus, overriding the others).
 *
 * The automatic edges grow with the square root of render distance, the distance actually drawn
 * (LLViewerCamera::getFar()): they fit 1% and 10% at 1024 m and stay usable down to 8 m.
 * Solid surfaces, haze and the water surface (waterF.glsl) for now: alpha objects and the
 * underwater view light themselves in their own shaders and need ksBandsF.glsl there.
 */
#ifndef KS_BANDS_H
#define KS_BANDS_H

#include <string>
#include <vector>

class LLGLSLShader;
class LLRenderTarget;
class LLVertexBuffer;

namespace KSBands
{
    void registerShader(std::vector<LLGLSLShader*>& shaders);
    bool createShader(S32 shader_level);
    void unloadShader();

    // The gain pass: run with mRT->screen bound, before local lights. No-op unless active.
    void render(LLRenderTarget& depth_target, LLVertexBuffer& screen_triangle);
    // The Show bands overlay: run on the finished picture. Never in snapshots.
    void renderShow(LLRenderTarget& depth_target, LLVertexBuffer& screen_triangle);

    // Sets the ksBandsF.glsl uniforms on a bound shader that links it, neutral when not active,
    // and the water brightness that only waterF.glsl reads. Every such shader must call this at
    // each bind: an unset gain would be black.
    void bindUniforms(LLGLSLShader& shader);

    // Whether auto-exposure must stop metering: bands change the luminance it reads, so it would
    // lift or drop the whole picture, My Lights included. Call once per frame, before metering.
    bool holdExposure();

    // Why bands that are switched on are not drawing, for the pane; empty when they are.
    std::string pausedText();

    // Current inner and outer edges, meters from the camera.
    void getEdges(F32& inner, F32& outer);

    // Moves a hand-set outer edge up to where getEdges() holds it, so its slider shows the real
    // value. For the pane: getEdges() keeps the render right on its own.
    void holdManualEdges();
}

#endif // KS_BANDS_H
