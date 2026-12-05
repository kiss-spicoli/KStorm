/**
 * @file asfloatermylights.cpp
 * @author chanayane@firestorm
 * @brief See asfloatermylights.h
 */

#include "llviewerprecompiledheaders.h"

#include "asfloatermylights.h"

#include <algorithm>

#include "asbackgroundisolate.h"
#include "aslightrigrenderer.h"
#include "kshairocclusion.h"
#include "llagent.h"
#include "llagentcamera.h"
#include "llcallbacklist.h"
#include "llcheckboxctrl.h"
#include "llcolorswatch.h"
#include "llcombobox.h"
#include "lldir.h"
#include "lldiriterator.h"
#include "llfile.h"
#include "llglstates.h"
#include "lllineeditor.h"
#include "llrender2dutils.h"
#include "llmotioncontroller.h"
#include "llnotificationsutil.h"
#include "llrender.h"
#include "llscrolllistctrl.h"
#include "llscrolllistitem.h"
#include "llsdserialize.h"
#include "llsliderctrl.h" // <KS:KS/> Fixed aim
#include "lltexturectrl.h"
#include "lluictrl.h"
#include "llviewercontrol.h"
#include "llviewerregion.h"
#include "llfloaterreg.h"
#include "llviewermenu.h"

#include <set>

namespace
{
    const std::string PRESET_SUBDIR = "as_light_presets";
    // Seconds of quiet after the last change before the autosave is written.
    const F32 AUTOSAVE_DELAY = 2.f;

    // <KS:KS> Fixed aim: value of the "Fixed aim" entry in the Aim at list
    const std::string AIM_FIXED = "fixed";
    // A fixed light's aim shows as fixed (the rig also needs Spotlight on to use it).
    bool showsFixedAim(const ASLightRig* rig)
    {
        return rig && rig->isFixed() && rig->mAimFixed;
    }
    // </KS:KS>
}

ASFloaterMyLights::ASFloaterMyLights(const LLSD& key)
:   LLFloater(key),
    mMasterEnabled(true),
    mLightList(nullptr),
    mNameEditor(nullptr),
    mDistanceSlider(nullptr),
    mHeightSlider(nullptr),
    mAzimuthSlider(nullptr),
    mIntensitySlider(nullptr),
    mRadiusSlider(nullptr),
    mFalloffSlider(nullptr),
    mColorSwatch(nullptr),
    mBoostSlider(nullptr),
    mLightOnCheck(nullptr),
    mPlacementCombo(nullptr),
    mPosXSlider(nullptr),
    mPosYSlider(nullptr),
    mPosZSlider(nullptr),
    mListFilterCombo(nullptr),
    mPresetRegionOnlyCheck(nullptr),
    mSpotCheck(nullptr),
    mAimJointCombo(nullptr),
    mAimYawSlider(nullptr),
    mAimPitchSlider(nullptr),
    mAimSlidersFixed(false), // <KS:KS/> Fixed aim
    mSpotFOVSlider(nullptr),
    mSpotFocusSlider(nullptr),
    mSpotAmbianceSlider(nullptr),
    mSpotTexturePicker(nullptr),
    mDarkCheck(nullptr),
    mMasterEnabledCheck(nullptr),
    mRenderBackendCombo(nullptr),
    mBackgroundCombo(nullptr),
    mBackgroundColorSwatch(nullptr),
    mShowOtherAvatarsCheck(nullptr),
    mFreezeAnimationsCheck(nullptr),
    mBeaconCheck(nullptr),
    mPresetNameEditor(nullptr),
    mPresetCombo(nullptr),
    mUpdatingControls(false),
    mFullHeight(0),
    mCollapsedHeight(0),
    mAutosaveDirty(false),
    mWasTeleporting(false)
{
}

ASFloaterMyLights::~ASFloaterMyLights()
{
    gIdleCallbacks.deleteFunction(onIdle, this);
}

bool ASFloaterMyLights::postBuild()
{
    mLightList = getChild<LLScrollListCtrl>("as_light_list");
    mNameEditor = getChild<LLLineEditor>("as_light_name");
    mDistanceSlider = getChild<LLUICtrl>("as_light_distance");
    mHeightSlider = getChild<LLUICtrl>("as_light_height");
    mAzimuthSlider = getChild<LLUICtrl>("as_light_azimuth");
    mIntensitySlider = getChild<LLUICtrl>("as_light_intensity");
    mRadiusSlider = getChild<LLUICtrl>("as_light_radius");
    mFalloffSlider = getChild<LLUICtrl>("as_light_falloff");
    mColorSwatch = getChild<LLColorSwatchCtrl>("as_light_color");
    mLightOnCheck = getChild<LLCheckBoxCtrl>("ks_light_on");
    // <KS:KS> Rigs as groups
    mRigEditor = getChild<LLLineEditor>("ks_light_rig");
    mRigOnCheck = getChild<LLCheckBoxCtrl>("ks_light_rig_on");
    // </KS:KS>
    mPlacementCombo = getChild<LLComboBox>("ks_light_placement");
    mPosXSlider = getChild<LLUICtrl>("ks_light_pos_x");
    mPosYSlider = getChild<LLUICtrl>("ks_light_pos_y");
    mPosZSlider = getChild<LLUICtrl>("ks_light_pos_z");
    mListFilterCombo = getChild<LLComboBox>("ks_light_list_filter");
    mPresetRegionOnlyCheck = getChild<LLCheckBoxCtrl>("ks_light_preset_region_only");
    mSpotCheck = getChild<LLCheckBoxCtrl>("ks_light_spot");
    mAimJointCombo = getChild<LLComboBox>("ks_light_aim_joint");
    mAimYawSlider = getChild<LLUICtrl>("ks_light_aim_yaw");
    mAimPitchSlider = getChild<LLUICtrl>("ks_light_aim_pitch");
    // <KS:KS> Fixed aim
    mAimYawToolTip = mAimYawSlider->getToolTip();
    mAimPitchToolTip = mAimPitchSlider->getToolTip();
    // </KS:KS>
    mSpotFOVSlider = getChild<LLUICtrl>("ks_light_spot_fov");
    mSpotFocusSlider = getChild<LLUICtrl>("ks_light_spot_focus");
    mSpotAmbianceSlider = getChild<LLUICtrl>("ks_light_spot_ambiance");
    mSpotTexturePicker = getChild<LLTextureCtrl>("ks_light_spot_texture");
    mDarkCheck = getChild<LLCheckBoxCtrl>("ks_light_spot_dark");
    mBoostSlider = getChild<LLUICtrl>("ks_light_boost");
    mMasterEnabledCheck = getChild<LLCheckBoxCtrl>("as_light_master_enabled");
    mRenderBackendCombo = getChild<LLComboBox>("as_light_render_backend");
    mBackgroundCombo = getChild<LLComboBox>("as_light_background");
    mBackgroundColorSwatch = getChild<LLColorSwatchCtrl>("as_light_background_color");
    mShowOtherAvatarsCheck = getChild<LLCheckBoxCtrl>("as_light_show_other_avatars");
    mFreezeAnimationsCheck = getChild<LLCheckBoxCtrl>("as_light_freeze_anim");
    mBeaconCheck = getChild<LLCheckBoxCtrl>("as_light_show_beacon");
    mPresetNameEditor = getChild<LLLineEditor>("as_light_preset_name");
    mPresetCombo = getChild<LLComboBox>("as_light_preset_combo");

    mLightList->setCommitOnSelectionChange(true);
    mLightList->setCommitCallback([this](LLUICtrl*, const LLSD&) { onLightSelected(); });
    getChild<LLUICtrl>("as_light_add")->setCommitCallback([this](LLUICtrl*, const LLSD&) { onAddLight(); });
    getChild<LLUICtrl>("as_light_delete")->setCommitCallback([this](LLUICtrl*, const LLSD&) { onDeleteLight(); });
    mNameEditor->setCommitCallback([this](LLUICtrl*, const LLSD&) { onNameChanged(); });
    mLightOnCheck->setCommitCallback([this](LLUICtrl*, const LLSD&) { onLightOnChanged(); });
    // <KS:KS> Rigs as groups
    mRigEditor->setCommitCallback([this](LLUICtrl*, const LLSD&) { onRigChanged(); });
    mRigOnCheck->setCommitCallback([this](LLUICtrl*, const LLSD&) { onRigOnChanged(); });
    // </KS:KS>
    mListFilterCombo->setCommitCallback([this](LLUICtrl*, const LLSD&) { onListFilterChanged(); });
    getChild<LLUICtrl>("ks_light_clear_region")->setCommitCallback([this](LLUICtrl*, const LLSD&) { onClearThisRegion(); });
    getChild<LLUICtrl>("ks_light_clear_away")->setCommitCallback([this](LLUICtrl*, const LLSD&) { onClearAwayLights(); });

    mPlacementCombo->setCommitCallback([this](LLUICtrl*, const LLSD&) { onPlacementChanged(); });
    getChild<LLUICtrl>("ks_light_place_camera")->setCommitCallback([this](LLUICtrl*, const LLSD&) { onPlaceAtCamera(); });
    getChild<LLUICtrl>("ks_light_place_focus")->setCommitCallback([this](LLUICtrl*, const LLSD&) { onPlaceAtCameraFocus(); });
    for (LLUICtrl* ctrl : { mPosXSlider, mPosYSlider, mPosZSlider })
    {
        ctrl->setCommitCallback([this](LLUICtrl*, const LLSD&) { onFixedOffsetChanged(); });
    }

    mDistanceSlider->setCommitCallback([this](LLUICtrl*, const LLSD&) { onDistanceChanged(); });
    mHeightSlider->setCommitCallback([this](LLUICtrl*, const LLSD&) { onHeightChanged(); });
    mAzimuthSlider->setCommitCallback([this](LLUICtrl*, const LLSD&) { onAzimuthChanged(); });
    mIntensitySlider->setCommitCallback([this](LLUICtrl*, const LLSD&) { onIntensityChanged(); });
    mRadiusSlider->setCommitCallback([this](LLUICtrl*, const LLSD&) { onRadiusChanged(); });
    mFalloffSlider->setCommitCallback([this](LLUICtrl*, const LLSD&) { onFalloffChanged(); });
    mColorSwatch->setCommitCallback([this](LLUICtrl*, const LLSD&) { onColorChanged(); });
    mBoostSlider->setCommitCallback([this](LLUICtrl*, const LLSD&) { onBoostChanged(); });

    for (LLUICtrl* ctrl : { (LLUICtrl*)mSpotCheck, (LLUICtrl*)mAimJointCombo, mAimYawSlider, mAimPitchSlider,
                            mSpotFOVSlider, mSpotFocusSlider, mSpotAmbianceSlider, (LLUICtrl*)mDarkCheck })
    {
        ctrl->setCommitCallback([this](LLUICtrl*, const LLSD&) { onSpotChanged(); });
    }
    // The picker applies immediately; "None"/cancel arrive through the cancel callback.
    mSpotTexturePicker->setCommitCallback([this](LLUICtrl*, const LLSD&) { onSpotTextureChanged(); });
    mSpotTexturePicker->setOnCancelCallback([this](LLUICtrl*, const LLSD&) { onSpotTextureChanged(); });
    mSpotTexturePicker->setOnSelectCallback([this](LLUICtrl*, const LLSD&) { onSpotTextureChanged(); });

    getChild<LLUICtrl>("as_light_preset_head")->setCommitCallback([this](LLUICtrl*, const LLSD&) { onPresetHead(); });
    getChild<LLUICtrl>("as_light_preset_chest")->setCommitCallback([this](LLUICtrl*, const LLSD&) { onPresetChest(); });
    getChild<LLUICtrl>("as_light_preset_back")->setCommitCallback([this](LLUICtrl*, const LLSD&) { onPresetBack(); });

    mMasterEnabledCheck->setCommitCallback([this](LLUICtrl*, const LLSD&) { onMasterEnabledChanged(); });
    mRenderBackendCombo->setCommitCallback([this](LLUICtrl*, const LLSD&) { onRenderBackendChanged(); });
    mBackgroundCombo->setCommitCallback([this](LLUICtrl*, const LLSD&) { onBackgroundModeChanged(); });
    mBackgroundColorSwatch->setCommitCallback([this](LLUICtrl*, const LLSD&) { onBackgroundColorChanged(); });
    mShowOtherAvatarsCheck->setCommitCallback([this](LLUICtrl*, const LLSD&) { onShowOtherAvatarsChanged(); });
    mFreezeAnimationsCheck->setCommitCallback([this](LLUICtrl*, const LLSD&) { onFreezeAnimationsChanged(); });
    mBeaconCheck->setCommitCallback([this](LLUICtrl*, const LLSD&) { onBeaconToggled(); });
    getChild<LLUICtrl>("as_light_open_poser")->setCommitCallback([this](LLUICtrl*, const LLSD&) { onOpenPoser(); });

    getChild<LLUICtrl>("as_light_save_preset")->setCommitCallback([this](LLUICtrl*, const LLSD&) { onSavePreset(); });
    getChild<LLUICtrl>("as_light_load_preset")->setCommitCallback([this](LLUICtrl*, const LLSD&) { onLoadPreset(); });
    // <KS:KS> Update rig
    getChild<LLUICtrl>("ks_light_update_preset")->setCommitCallback([this](LLUICtrl*, const LLSD&) { onUpdateRig(); });
    getChild<LLUICtrl>("ks_light_add_preset")->setCommitCallback([this](LLUICtrl*, const LLSD&) { onAddRig(); });
    getChild<LLUICtrl>("ks_light_update_light")->setCommitCallback([this](LLUICtrl*, const LLSD&) { onUpdateLight(); });
    refreshUpdateRig();
    // </KS:KS>

    mFreezeAnimationsCheck->setValue(LLMotionController::getCurrentTimeFactor() == 0.f);
    mBeaconCheck->setValue(gSavedSettings.getBOOL("ASRenderLightBeacon"));
    mMasterEnabled = gSavedSettings.getBOOL("ASLightRigMasterEnabled");
    mMasterEnabledCheck->setValue(mMasterEnabled);
    mRenderBackendCombo->setValue(gSavedSettings.getString("ASLightRigRenderBackend"));
    // Eye-specular masking lives in the direct shader path only.
    getChild<LLUICtrl>("as_light_no_eye_specular")->setEnabled(ASLightRigRenderer::usesShaderBackend());
    // <KS:KS> Eye mask radius control, same backend rule as the checkbox
    getChild<LLUICtrl>("ks_light_eye_mask_radius")->setEnabled(ASLightRigRenderer::usesShaderBackend());
    // </KS:KS>
    mShowOtherAvatarsCheck->setValue(gSavedSettings.getBOOL("ASLightRigShowOtherAvatars"));
    mListFilterCombo->setValue("active");

    // The spot section is the bottom band of the XUI, starting at its header;
    // collapsing keeps everything above it plus the same bottom margin.
    mFullHeight = getRect().getHeight();
    const S32 SPOT_SECTION_MARGIN = 22;
    mCollapsedHeight = mFullHeight - getChild<LLView>("ks_light_spot_label")->getRect().mTop + SPOT_SECTION_MARGIN;
    updateSpotSectionVisibility();

    setControlsEnabled(false);
    refreshPresetList();
    loadLightsFromFile(getAutosaveFilename());

    gIdleCallbacks.addFunction(onIdle, this);

    return true;
}

void ASFloaterMyLights::onOpen(const LLSD& key)
{
    LLFloater::onOpen(key);
    // A saved rect may come from the other backend's height.
    updateSpotSectionVisibility();
}

void ASFloaterMyLights::onClose(bool app_quitting)
{
    // Lights are meant to survive a plain close/reopen -- only destroy them
    // when the viewer itself is quitting, since the underlying objects
    // can't outlive the process anyway (no session persistence besides an
    // explicit "Save preset..."). On quit, silently auto-save the current
    // rig to a fixed per-account file first, so it's restored automatically
    // next login without the user needing to manage a named preset for it.
    if (app_quitting)
    {
        saveLightsToFile(getAutosaveFilename());

        for (auto& rig : mLights)
        {
            rig->destroy();
        }
        mLights.clear();
        mSelectedLightId.setNull();
        rebuildList();
        setControlsEnabled(false);
    }

    // Isolate-background mode survives a plain close/reopen, same as the
    // lights themselves -- closing the floater is just hiding the panel,
    // not leaving photography mode. It must never survive an actual viewer
    // quit though, since ASBackgroundIsolate relies on static state that
    // would otherwise leave next session's world view stuck black/white
    // with no floater open to explain why.
    if (app_quitting)
    {
        ASBackgroundIsolate::setActive(false, LLColor4::black);
        ASBackgroundIsolate::restoreAllHiddenDrawables();
        mBackgroundCombo->setValue("None");
    }

    LLFloater::onClose(app_quitting);
}

// static
void ASFloaterMyLights::renderAllLightBeacons()
{
    // Hair occlusion proxies share the beacons' UI-debug gate (no snapshots).
    KSHairOcclusion::renderProxies();

    if (!gSavedSettings.getBOOL("ASRenderLightBeacon"))
    {
        return;
    }

    ASFloaterMyLights* self = LLFloaterReg::findTypedInstance<ASFloaterMyLights>("as_my_lights");
    if (!self)
    {
        return;
    }

    static const F32 ARM_LENGTH = 0.15f;

    LLGLSUIDefault gls_ui;
    LLGLDepthTest gls_depth(GL_TRUE);
    gUIProgram.bind();
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.setLineWidth(2.f);
    gGL.begin(LLRender::LINES);
    for (const auto& rig : self->mLights)
    {
        if ((!rig->isCreated() && !ASLightRigRenderer::usesShaderBackend()) ||
            !rig->isEnabled() || rig->isDormant())
        {
            continue;
        }
        // Beacon color matches this light's own color, so it's easy to tell
        // which beacon belongs to which light when several are on screen.
        gGL.color4fv(linearColor4(LLColor4(rig->mColor, 1.f)).mV);
        const LLVector3 pos = rig->getObjectPositionAgent();
        gGL.vertex3f(pos.mV[VX] - ARM_LENGTH, pos.mV[VY], pos.mV[VZ]);
        gGL.vertex3f(pos.mV[VX] + ARM_LENGTH, pos.mV[VY], pos.mV[VZ]);
        gGL.vertex3f(pos.mV[VX], pos.mV[VY] - ARM_LENGTH, pos.mV[VZ]);
        gGL.vertex3f(pos.mV[VX], pos.mV[VY] + ARM_LENGTH, pos.mV[VZ]);
        gGL.vertex3f(pos.mV[VX], pos.mV[VY], pos.mV[VZ] - ARM_LENGTH);
        gGL.vertex3f(pos.mV[VX], pos.mV[VY], pos.mV[VZ] + ARM_LENGTH);
        if (rig->mSpot && !ASLightRigRenderer::usesShaderBackend())
        {
            // Spot: one longer arm along the projection direction, growing
            // with the light's strength (1 m per 20 m of radius x intensity).
            const F32 aim_length = 0.4f + rig->mRadius * rig->mIntensity / 20.f;
            const LLVector3 tip = pos + rig->getAimDirection() * aim_length;
            if (rig->mDark)
            {
                // Dark spot: dashed arm, every other of DASHES segments.
                static const S32 DASHES = 8;
                for (S32 i = 0; i < DASHES; i += 2)
                {
                    gGL.vertex3fv(lerp(pos, tip, (F32)i / DASHES).mV);
                    gGL.vertex3fv(lerp(pos, tip, (F32)(i + 1) / DASHES).mV);
                }
            }
            else
            {
                gGL.vertex3fv(pos.mV);
                gGL.vertex3fv(tip.mV);
            }
        }
    }
    gGL.end();
}

// static
void ASFloaterMyLights::onIdle(void* userdata)
{
    ASFloaterMyLights* self = static_cast<ASFloaterMyLights*>(userdata);
    self->updateLights();
}

void ASFloaterMyLights::updateLights()
{
    // The toolbar checkbox writes the shared master setting directly, so
    // mirror external changes into the live rig without altering its setup.
    const bool master_enabled = gSavedSettings.getBOOL("ASLightRigMasterEnabled");
    if (master_enabled != mMasterEnabled)
    {
        mMasterEnabled = master_enabled;
        mMasterEnabledCheck->setValue(mMasterEnabled);
        for (auto& rig : mLights)
        {
            rig->setEnabled(mMasterEnabled);
        }
    }

    std::vector<ASLightRigRenderer::Light> shader_lights;
    std::vector<bool> dormant;
    dormant.reserve(mLights.size());
    // Boosted LLVOVolume lights, read by the renderer's colour sites.
    std::map<LLUUID, F32> boosts;
    // Dark LLVOVolume spots, drawn by KSDarkLight instead of the light passes.
    std::set<LLUUID> dark_lights;
    for (auto& rig : mLights)
    {
        rig->updateTransform();
        dormant.push_back(rig->isDormant());
        if (rig->isCreated() && rig->mBoost != 1.f)
        {
            boosts[rig->getObjectId()] = rig->mBoost;
        }
        if (rig->isCreated() && rig->mSpot && rig->mDark)
        {
            dark_lights.insert(rig->getObjectId());
        }
        // Dormant fixed lights have no position in any loaded region.
        if (rig->isEnabled() && !rig->isDormant())
        {
            ASLightRigRenderer::Light light;
            light.position_agent = rig->getObjectPositionAgent();
            light.color_srgb = rig->mColor;
            // The shader backend has no 0-1 clamp: apply the boost directly.
            light.intensity = rig->mIntensity * rig->mBoost;
            light.radius = rig->mRadius;
            light.falloff = rig->mFalloff;
            shader_lights.push_back(light);
        }
    }
    ASLightRigRenderer::setLights(shader_lights);
    ASLightRigRenderer::setLightBoosts(boosts);
    ASLightRigRenderer::setDarkLights(dark_lights);

    // After a teleport, show the lights of the arrival region: switch to
    // Active here and select its first light (if any).
    const bool teleporting = gAgent.getTeleportState() != LLAgent::TELEPORT_NONE;
    const bool teleport_done = mWasTeleporting && !teleporting;
    mWasTeleporting = teleporting;

    // "Active here" depends on the agent's region (teleports and walking
    // across borders), and the "(away: ...)" tags on dormancy, which changes
    // as regions load and unload.
    const LLViewerRegion* agent_region = gAgent.getRegion();
    const std::string region_name = agent_region ? agent_region->getName() : std::string();
    const bool region_changed = (region_name != mLastRegionName);
    mLastRegionName = region_name;

    if (teleport_done)
    {
        mLastDormant = dormant;
        mListFilterCombo->setValue("active");
        selectFirstListedLight();
    }
    else if (region_changed || dormant != mLastDormant)
    {
        mLastDormant = dormant;
        rebuildList();
        refreshControlsFromSelectedLight();
    }

    if (mAutosaveDirty && mAutosaveTimer.getElapsedTimeF32() > AUTOSAVE_DELAY)
    {
        mAutosaveDirty = false;
        saveLightsToFile(getAutosaveFilename());
    }

    // Keep ASBackgroundIsolate's exempt-object set current -- cheap (a
    // small set copy) and simplest way to handle lights being added/
    // removed/enabled while isolate mode is active, without a separate
    // change-notification path.
    const std::set<LLUUID> rig_ids = getLightRigObjectIds();
    ASBackgroundIsolate::setLightRigIds(rig_ids);
    // "Only My Lights" keeps these and drops every other local light.
    ASLightRigRenderer::setLightRigIds(rig_ids);
}

std::set<LLUUID> ASFloaterMyLights::getLightRigObjectIds() const
{
    std::set<LLUUID> ids;
    for (const auto& rig : mLights)
    {
        if (rig->isCreated())
        {
            ids.insert(rig->getObjectId());
        }
    }
    return ids;
}

//
// List panel
//

void ASFloaterMyLights::onAddLight()
{
    auto rig = std::make_unique<ASLightRig>();
    rig->mName = llformat("Light %d", (int)mLights.size() + 1);
    rig->setEnabled(mMasterEnabled);
    rig->create();

    // New lights follow the avatar, so they are always listed.
    mSelectedLightId = rig->mId;
    mLights.push_back(std::move(rig));

    rebuildList();
    refreshControlsFromSelectedLight();
    markDirty();
}

void ASFloaterMyLights::onDeleteLight()
{
    LLScrollListItem* item = mLightList->getFirstSelected();
    if (!item)
    {
        return;
    }

    const LLUUID id = item->getValue().asUUID();
    auto it = std::find_if(mLights.begin(), mLights.end(),
        [&id](const std::unique_ptr<ASLightRig>& rig) { return rig->mId == id; });
    if (it != mLights.end())
    {
        (*it)->destroy();
        mLights.erase(it);
    }

    mLightList->deleteSelectedItems();

    // Select the first light still listed, if any.
    mSelectedLightId.setNull();
    for (const auto& rig : mLights)
    {
        if (isListed(rig.get()))
        {
            mSelectedLightId = rig->mId;
            break;
        }
    }
    rebuildList();
    refreshControlsFromSelectedLight();
    markDirty();
}

void ASFloaterMyLights::confirmDeleteLights(const std::string& message,
                                            std::function<bool(const ASLightRig&)> pred)
{
    S32 count = 0;
    for (const auto& rig : mLights)
    {
        count += pred(*rig) ? 1 : 0;
    }
    if (count == 0)
    {
        return;
    }

    LLSD args;
    args["MESSAGE"] = llformat("%s (%d light%s)", message.c_str(), count, count == 1 ? "" : "s");
    LLHandle<LLFloater> handle = getHandle();
    LLNotificationsUtil::add("GenericAlertYesCancel", args, LLSD(),
        [handle, pred](const LLSD& notification, const LLSD& response)
        {
            ASFloaterMyLights* self = static_cast<ASFloaterMyLights*>(handle.get());
            if (!self || LLNotificationsUtil::getSelectedOption(notification, response) != 0)
            {
                return;
            }
            for (auto it = self->mLights.begin(); it != self->mLights.end();)
            {
                if (pred(**it))
                {
                    (*it)->destroy();
                    it = self->mLights.erase(it);
                }
                else
                {
                    ++it;
                }
            }
            if (!self->getSelectedLight())
            {
                self->mSelectedLightId.setNull();
            }
            self->rebuildList();
            self->refreshControlsFromSelectedLight();
            self->markDirty();
        });
}

void ASFloaterMyLights::onClearThisRegion()
{
    const LLViewerRegion* region = gAgent.getRegion();
    if (!region)
    {
        return;
    }
    const std::string name = region->getName();
    confirmDeleteLights("Delete every fixed light placed in " + name + "?",
        [name](const ASLightRig& rig)
        {
            return rig.isFixed() && rig.mRegionName == name && rig.mGrid == ASLightRig::currentGrid();
        });
}

void ASFloaterMyLights::onClearAwayLights()
{
    confirmDeleteLights("Delete every fixed light in regions that are not loaded?",
        [](const ASLightRig& rig) { return rig.isDormant(); });
}

void ASFloaterMyLights::onListFilterChanged()
{
    rebuildList();
    refreshControlsFromSelectedLight();
}

bool ASFloaterMyLights::isListed(const ASLightRig* rig) const
{
    // Active here: worn (following) lights and fixed lights placed in the
    // agent's own region. Lights in loaded neighbours still shine but are
    // listed only under All lights.
    return mListFilterCombo->getValue().asString() == "all" ||
           !rig->isFixed() || rig->belongsToRegion(gAgent.getRegion());
}

void ASFloaterMyLights::selectFirstListedLight()
{
    mSelectedLightId.setNull();
    for (const auto& rig : mLights)
    {
        if (isListed(rig.get()))
        {
            mSelectedLightId = rig->mId;
            break;
        }
    }
    rebuildList();
    refreshControlsFromSelectedLight();
}

// static
std::string ASFloaterMyLights::getRowLabel(const ASLightRig* rig)
{
    std::string label = rig->mName;
    // <KS:KS> Rigs as groups: the light's rig, and "(rig off)" while its rig is switched off
    if (!rig->mRig.empty())
    {
        label += " [" + rig->mRig + "]";
    }
    if (!rig->isRigOn())
    {
        label += " (rig off)";
    }
    // </KS:KS>
    if (!rig->isLightOn())
    {
        label += " (off)";
    }
    if (rig->isDormant())
    {
        label += " (away: " + rig->mRegionName + ")";
    }
    return label;
}

void ASFloaterMyLights::onLightSelected()
{
    LLScrollListItem* item = mLightList->getFirstSelected();
    if (!item)
    {
        return;
    }
    mSelectedLightId = item->getValue().asUUID();
    refreshControlsFromSelectedLight();
}

void ASFloaterMyLights::selectLight(const LLUUID& id)
{
    mSelectedLightId = id;
    mLightList->setSelectedByValue(LLSD(id), true);
    refreshControlsFromSelectedLight();
}

ASLightRig* ASFloaterMyLights::getSelectedLight()
{
    for (auto& rig : mLights)
    {
        if (rig->mId == mSelectedLightId)
        {
            return rig.get();
        }
    }
    return nullptr;
}

void ASFloaterMyLights::onNameChanged()
{
    ASLightRig* rig = getSelectedLight();
    if (!rig)
    {
        return;
    }
    rig->mName = mNameEditor->getText();
    refreshListRow(rig);
    markDirty();
}

void ASFloaterMyLights::refreshListRow(const ASLightRig* rig)
{
    LLScrollListItem* item = mLightList->getItem(LLSD(rig->mId));
    if (item)
    {
        item->getColumn(0)->setValue(getRowLabel(rig));
    }
}

void ASFloaterMyLights::rebuildList()
{
    mLightList->deleteAllItems();
    bool selected_listed = false;
    for (const auto& rig : mLights)
    {
        if (!isListed(rig.get()))
        {
            continue;
        }
        LLSD row;
        row["columns"][0]["column"] = "name";
        row["columns"][0]["value"] = getRowLabel(rig.get());
        row["value"] = rig->mId;
        mLightList->addElement(row, ADD_BOTTOM);
        selected_listed |= (rig->mId == mSelectedLightId);
    }

    // A selection hidden by the filter is dropped so the editor never shows
    // a light that is not in the list.
    if (selected_listed)
    {
        mLightList->setSelectedByValue(LLSD(mSelectedLightId), true);
    }
    else
    {
        mSelectedLightId.setNull();
    }
}

//
// Edit controls
//

void ASFloaterMyLights::setControlsEnabled(bool enabled)
{
    mNameEditor->setEnabled(enabled);
    mDistanceSlider->setEnabled(enabled);
    mHeightSlider->setEnabled(enabled);
    mAzimuthSlider->setEnabled(enabled);
    mIntensitySlider->setEnabled(enabled);
    mRadiusSlider->setEnabled(enabled);
    mFalloffSlider->setEnabled(enabled);
    mColorSwatch->setEnabled(enabled);
    mBoostSlider->setEnabled(enabled);
    getChild<LLUICtrl>("as_light_preset_head")->setEnabled(enabled);
    getChild<LLUICtrl>("as_light_preset_chest")->setEnabled(enabled);
    getChild<LLUICtrl>("as_light_preset_back")->setEnabled(enabled);
    getChild<LLUICtrl>("as_light_delete")->setEnabled(enabled);
    mLightOnCheck->setEnabled(enabled);
    // <KS:KS> Rigs as groups (Rig on also needs the light to have a rig)
    mRigEditor->setEnabled(enabled);
    getChild<LLUICtrl>("ks_light_update_light")->setEnabled(enabled);
    refreshRigOn();
    // </KS:KS>
    mPlacementCombo->setEnabled(enabled);
    updatePlacementControls();
    updateSpotControlsEnabled();
}

void ASFloaterMyLights::updatePlacementControls()
{
    static const char* const FOLLOW_CONTROLS[] = {
        "as_light_preset_head", "as_light_preset_chest", "as_light_preset_back",
        "as_light_distance", "as_light_height", "as_light_azimuth" };
    static const char* const FIXED_CONTROLS[] = {
        "ks_light_place_camera", "ks_light_place_focus",
        "ks_light_pos_x", "ks_light_pos_y", "ks_light_pos_z", "ks_light_region" };

    const ASLightRig* rig = getSelectedLight();
    const bool fixed = rig && rig->isFixed();
    for (const char* name : FOLLOW_CONTROLS)
    {
        getChild<LLView>(name)->setVisible(!fixed);
    }
    for (const char* name : FIXED_CONTROLS)
    {
        getChild<LLView>(name)->setVisible(fixed);
    }

    // Placing works even while dormant (it re-places the light here);
    // offsets need the home region to be loaded to be seen.
    const bool editable_pos = fixed && !rig->isDormant();
    getChild<LLUICtrl>("ks_light_place_camera")->setEnabled(rig != nullptr);
    getChild<LLUICtrl>("ks_light_place_focus")->setEnabled(rig != nullptr);
    mPosXSlider->setEnabled(editable_pos);
    mPosYSlider->setEnabled(editable_pos);
    mPosZSlider->setEnabled(editable_pos);
}

void ASFloaterMyLights::updateSpotControlsEnabled()
{
    // Spots exist only as LLVOVolume projectors; the shader backend is point-only.
    const ASLightRig* rig = getSelectedLight();
    const bool can_spot = rig && !ASLightRigRenderer::usesShaderBackend();
    const bool spot_on = can_spot && rig->mSpot;
    mSpotCheck->setEnabled(can_spot);
    mAimJointCombo->setEnabled(spot_on);
    // <KS:KS> Fixed aim: only a fixed light can aim in a set direction
    if (rig)
    {
        mAimJointCombo->setEnabledByValue(AIM_FIXED, rig->isFixed());
    }
    // </KS:KS>
    mAimYawSlider->setEnabled(spot_on);
    mAimPitchSlider->setEnabled(spot_on);
    mSpotFOVSlider->setEnabled(spot_on);
    mSpotFocusSlider->setEnabled(spot_on);
    // A dark spot has no ambiance (KSDarkLight ignores it).
    mSpotAmbianceSlider->setEnabled(spot_on && !rig->mDark);
    mSpotTexturePicker->setEnabled(spot_on);
    mDarkCheck->setEnabled(spot_on);
}

void ASFloaterMyLights::refreshControlsFromSelectedLight()
{
    ASLightRig* rig = getSelectedLight();
    if (!rig)
    {
        setControlsEnabled(false);
        return;
    }

    setControlsEnabled(true);

    mUpdatingControls = true;
    mNameEditor->setText(rig->mName);
    mLightOnCheck->setValue(rig->isLightOn());
    // <KS:KS> Rigs as groups
    mRigEditor->setText(rig->mRig);
    refreshRigOn();
    // </KS:KS>
    mPlacementCombo->setValue(rig->isFixed() ? "fixed" : "follow");
    mPosXSlider->setValue(rig->mFixedOffset.mV[VX]);
    mPosYSlider->setValue(rig->mFixedOffset.mV[VY]);
    mPosZSlider->setValue(rig->mFixedOffset.mV[VZ]);
    getChild<LLUICtrl>("ks_light_region")->setValue(
        !rig->isFixed() ? std::string()
        : rig->isDormant() ? "Region: " + rig->mRegionName + " (away)"
        : "Region: " + rig->mRegionName);
    mDistanceSlider->setValue(rig->mDistance);
    mHeightSlider->setValue(rig->mHeight);
    mAzimuthSlider->setValue(rig->mAzimuth);
    mIntensitySlider->setValue(rig->mIntensity);
    mRadiusSlider->setValue(rig->mRadius);
    mFalloffSlider->setValue(rig->mFalloff);
    mColorSwatch->set(LLColor4(rig->mColor));
    mSpotCheck->setValue(rig->mSpot);
    // <KS:KS> Fixed aim: the list shows "Fixed aim", and the aim sliders hold a
    // world direction instead of joint offsets
    // mAimJointCombo->setValue(rig->mAimJoint);
    // mAimYawSlider->setValue(rig->mAimYaw);
    // mAimPitchSlider->setValue(rig->mAimPitch);
    mAimJointCombo->setValue(showsFixedAim(rig) ? AIM_FIXED : rig->mAimJoint);
    configureAimSliders(showsFixedAim(rig));
    mAimYawSlider->setValue(mAimSlidersFixed ? rig->mAimHeading : rig->mAimYaw);
    mAimPitchSlider->setValue(mAimSlidersFixed ? rig->mAimElevation : rig->mAimPitch);
    // </KS:KS>
    mSpotFOVSlider->setValue(rig->mSpotFOV * RAD_TO_DEG);
    mSpotFocusSlider->setValue(rig->mSpotFocus);
    mSpotAmbianceSlider->setValue(rig->mSpotAmbiance);
    mSpotTexturePicker->setImageAssetID(rig->mSpotTexture);
    mDarkCheck->setValue(rig->mDark);
    mBoostSlider->setValue(rig->mBoost);
    mUpdatingControls = false;
    updatePlacementControls();
    updateSpotControlsEnabled();
}

void ASFloaterMyLights::onLightOnChanged()
{
    if (mUpdatingControls) return;
    ASLightRig* rig = getSelectedLight();
    if (!rig) return;
    rig->setLightOn(mLightOnCheck->get());
    refreshListRow(rig);
    markDirty();
}

// <KS:KS> Rigs as groups: the selected light joins the rig typed in the Rig box (none when empty), taking that
// rig's switch so the rig stays switched as one
void ASFloaterMyLights::onRigChanged()
{
    if (mUpdatingControls) return;
    ASLightRig* rig = getSelectedLight();
    if (!rig) return;
    std::string name = mRigEditor->getText();
    LLStringUtil::trim(name);
    rig->mRig = name;
    bool rig_on = true;
    for (const auto& other : mLights)
    {
        if (other.get() != rig && !name.empty() && other->mRig == name)
        {
            rig_on = other->isRigOn();
            break;
        }
    }
    rig->setRigOn(rig_on);
    refreshListRow(rig);
    refreshRigOn();
    markDirty();
}

// Rig on: switches every light of the selected light's rig, listed here or not
void ASFloaterMyLights::onRigOnChanged()
{
    if (mUpdatingControls) return;
    const ASLightRig* selected = getSelectedLight();
    if (!selected || selected->mRig.empty()) return;
    const std::string name = selected->mRig;
    const bool on = mRigOnCheck->get();
    for (auto& rig : mLights)
    {
        if (rig->mRig == name)
        {
            rig->setRigOn(on);
            refreshListRow(rig.get());
        }
    }
    markDirty();
}

void ASFloaterMyLights::refreshRigOn()
{
    const ASLightRig* rig = getSelectedLight();
    const bool has_rig = rig && !rig->mRig.empty();
    mRigOnCheck->setEnabled(has_rig);
    mRigOnCheck->setValue(rig ? rig->isRigOn() : true);
    mRigOnCheck->setToolTip(has_rig
        ? "Turns every light of the rig \"" + rig->mRig + "\" on or off together, keeping their settings and "
          "their own On. Enable My Lights still switches every light at once."
        : "Give this light a rig in the Rig box to switch it with the other lights of that rig.");
}
// </KS:KS>

void ASFloaterMyLights::onPlacementChanged()
{
    if (mUpdatingControls) return;
    ASLightRig* rig = getSelectedLight();
    if (!rig) return;
    if (mPlacementCombo->getValue().asString() == "fixed")
    {
        // Freeze the light where it is now; a light that has never been
        // positioned (switched off since creation) goes to the camera.
        rig->makeFixedHere(gAgentCamera.getCameraPositionGlobal());
        // <KS:KS> Fixed aim: a spot made fixed keeps its beam where it points now
        if (rig->mSpot)
        {
            rig->fixAimHere();
        }
        // </KS:KS>
    }
    else
    {
        rig->makeFollow();
    }
    refreshListRow(rig);
    refreshControlsFromSelectedLight();
    markDirty();
}

void ASFloaterMyLights::placeSelectedAt(const LLVector3d& pos_global)
{
    ASLightRig* rig = getSelectedLight();
    if (!rig || !rig->placeAt(pos_global))
    {
        return; // no loaded region contains pos_global
    }
    refreshListRow(rig);
    refreshControlsFromSelectedLight();
    markDirty();
}

void ASFloaterMyLights::onPlaceAtCamera()
{
    placeSelectedAt(gAgentCamera.getCameraPositionGlobal());
}

void ASFloaterMyLights::onPlaceAtCameraFocus()
{
    placeSelectedAt(gAgentCamera.getFocusGlobal());
}

void ASFloaterMyLights::onFixedOffsetChanged()
{
    if (mUpdatingControls) return;
    ASLightRig* rig = getSelectedLight();
    if (!rig || !rig->isFixed()) return;
    rig->setFixedOffset(LLVector3((F32)mPosXSlider->getValue().asReal(),
                                  (F32)mPosYSlider->getValue().asReal(),
                                  (F32)mPosZSlider->getValue().asReal()));
    markDirty();
}

void ASFloaterMyLights::onSpotChanged()
{
    if (mUpdatingControls) return;
    ASLightRig* rig = getSelectedLight();
    if (!rig) return;
    rig->mSpot = mSpotCheck->get();
    // <KS:KS> Fixed aim: "Fixed aim" starts from where the beam points now; a joint
    // aims at and follows that joint
    // rig->mAimJoint = mAimJointCombo->getValue().asString();
    const std::string aim = mAimJointCombo->getValue().asString();
    if (aim == AIM_FIXED)
    {
        if (!rig->mAimFixed)
        {
            rig->fixAimHere();
        }
    }
    else
    {
        rig->mAimFixed = false;
        rig->mAimJoint = aim;
    }
    // </KS:KS>
    // <KS:KS> Fixed aim: the sliders hold the heading/elevation while they show them
    // rig->mAimYaw = (F32)mAimYawSlider->getValue().asReal();
    // rig->mAimPitch = (F32)mAimPitchSlider->getValue().asReal();
    if (mAimSlidersFixed)
    {
        // Unless a joint was just chosen: then the sliders still show the old heading/elevation.
        if (rig->mAimFixed)
        {
            rig->mAimHeading = (F32)mAimYawSlider->getValue().asReal();
            rig->mAimElevation = (F32)mAimPitchSlider->getValue().asReal();
        }
    }
    else
    {
        rig->mAimYaw = (F32)mAimYawSlider->getValue().asReal();
        rig->mAimPitch = (F32)mAimPitchSlider->getValue().asReal();
    }
    // </KS:KS>
    rig->mSpotFOV = (F32)mSpotFOVSlider->getValue().asReal() * DEG_TO_RAD;
    rig->mSpotFocus = (F32)mSpotFocusSlider->getValue().asReal();
    rig->mSpotAmbiance = (F32)mSpotAmbianceSlider->getValue().asReal();
    rig->mDark = mDarkCheck->get();
    rig->applyParams();
    rig->updateTransform();
    updateSpotControlsEnabled();
    // <KS:KS> Fixed aim: switching between Fixed aim and a joint changes what the aim sliders show
    if (showsFixedAim(rig) != mAimSlidersFixed)
    {
        refreshControlsFromSelectedLight();
    }
    // </KS:KS>
    markDirty();
}

// <KS:KS> Fixed aim
void ASFloaterMyLights::configureAimSliders(bool fixed_aim)
{
    mAimSlidersFixed = fixed_aim;
    LLSliderCtrl* yaw = dynamic_cast<LLSliderCtrl*>(mAimYawSlider);
    LLSliderCtrl* pitch = dynamic_cast<LLSliderCtrl*>(mAimPitchSlider);
    if (!yaw || !pitch)
    {
        return;
    }
    if (fixed_aim)
    {
        yaw->setMinValue(0.f);
        yaw->setMaxValue(359.9f);
        yaw->setLabel(std::string("Aim heading (deg)"));
        yaw->setToolTip(std::string("Compass direction of the beam: 0 north, 90 east, 180 south, 270 west."));
        pitch->setLabel(std::string("Aim elevation (deg)"));
        pitch->setToolTip(std::string("Height of the beam: -90 straight down, 0 level, 90 straight up."));
    }
    else
    {
        yaw->setMinValue(-90.f);
        yaw->setMaxValue(90.f);
        // Same labels as the XUI (LLSliderCtrl cannot read its label back).
        yaw->setLabel(std::string("Aim yaw (deg)"));
        yaw->setToolTip(mAimYawToolTip);
        pitch->setLabel(std::string("Aim pitch (deg)"));
        pitch->setToolTip(mAimPitchToolTip);
    }
}
// </KS:KS>

void ASFloaterMyLights::onSpotTextureChanged()
{
    if (mUpdatingControls) return;
    ASLightRig* rig = getSelectedLight();
    if (!rig) return;
    rig->mSpotTexture = mSpotTexturePicker->getImageAssetID(); // null = plain white
    rig->applyParams();
    markDirty();
}

void ASFloaterMyLights::onDistanceChanged()
{
    if (mUpdatingControls) return;
    ASLightRig* rig = getSelectedLight();
    if (!rig) return;
    rig->mDistance = (F32)mDistanceSlider->getValue().asReal();
    rig->updateTransform();
    markDirty();
}

void ASFloaterMyLights::onHeightChanged()
{
    if (mUpdatingControls) return;
    ASLightRig* rig = getSelectedLight();
    if (!rig) return;
    rig->mHeight = (F32)mHeightSlider->getValue().asReal();
    rig->updateTransform();
    markDirty();
}

void ASFloaterMyLights::onAzimuthChanged()
{
    if (mUpdatingControls) return;
    ASLightRig* rig = getSelectedLight();
    if (!rig) return;
    rig->mAzimuth = (F32)mAzimuthSlider->getValue().asReal();
    rig->updateTransform();
    markDirty();
}

void ASFloaterMyLights::onIntensityChanged()
{
    if (mUpdatingControls) return;
    ASLightRig* rig = getSelectedLight();
    if (!rig) return;
    rig->mIntensity = (F32)mIntensitySlider->getValue().asReal();
    rig->applyParams();
    markDirty();
}

void ASFloaterMyLights::onRadiusChanged()
{
    if (mUpdatingControls) return;
    ASLightRig* rig = getSelectedLight();
    if (!rig) return;
    rig->mRadius = (F32)mRadiusSlider->getValue().asReal();
    rig->applyParams();
    markDirty();
}

void ASFloaterMyLights::onFalloffChanged()
{
    if (mUpdatingControls) return;
    ASLightRig* rig = getSelectedLight();
    if (!rig) return;
    rig->mFalloff = (F32)mFalloffSlider->getValue().asReal();
    rig->applyParams();
    markDirty();
}

void ASFloaterMyLights::onColorChanged()
{
    if (mUpdatingControls) return;
    ASLightRig* rig = getSelectedLight();
    if (!rig) return;
    rig->mColor = LLColor3(mColorSwatch->get());
    rig->applyParams();
    markDirty();
}

void ASFloaterMyLights::onBoostChanged()
{
    if (mUpdatingControls) return;
    ASLightRig* rig = getSelectedLight();
    if (!rig) return;
    // Applied at render time; updateLights() publishes it next idle tick.
    rig->mBoost = llclamp((F32)mBoostSlider->getValue().asReal(),
                          ASLightRig::MIN_BOOST, ASLightRig::MAX_BOOST);
    markDirty();
}

void ASFloaterMyLights::onPresetHead()
{
    ASLightRig* rig = getSelectedLight();
    if (!rig) return;
    rig->mAnchorJoint = "mHead";
    rig->mDistance = 0.4f;
    rig->mHeight = 0.f;
    rig->mAzimuth = 0.f;
    refreshControlsFromSelectedLight();
    rig->updateTransform();
    markDirty();
}

void ASFloaterMyLights::onPresetChest()
{
    ASLightRig* rig = getSelectedLight();
    if (!rig) return;
    rig->mAnchorJoint = "mChest";
    rig->mDistance = 0.5f;
    rig->mHeight = 0.f;
    rig->mAzimuth = 0.f;
    refreshControlsFromSelectedLight();
    rig->updateTransform();
    markDirty();
}

void ASFloaterMyLights::onPresetBack()
{
    ASLightRig* rig = getSelectedLight();
    if (!rig) return;
    rig->mAnchorJoint = "mChest";
    rig->mDistance = 0.5f;
    rig->mHeight = 0.f;
    rig->mAzimuth = 180.f;
    refreshControlsFromSelectedLight();
    rig->updateTransform();
    markDirty();
}

//
// Master switch / background / freeze animations / beacon / poser
//

void ASFloaterMyLights::onMasterEnabledChanged()
{
    mMasterEnabled = mMasterEnabledCheck->get();
    gSavedSettings.setBOOL("ASLightRigMasterEnabled", mMasterEnabled);
    for (auto& rig : mLights)
    {
        rig->setEnabled(mMasterEnabled);
    }
}

void ASFloaterMyLights::onRenderBackendChanged()
{
    gSavedSettings.setString("ASLightRigRenderBackend", mRenderBackendCombo->getValue().asString());
    getChild<LLUICtrl>("as_light_no_eye_specular")->setEnabled(ASLightRigRenderer::usesShaderBackend());
    // <KS:KS> Eye mask radius control, same backend rule as the checkbox
    getChild<LLUICtrl>("ks_light_eye_mask_radius")->setEnabled(ASLightRigRenderer::usesShaderBackend());
    // </KS:KS>
    updateLights();
    updateSpotSectionVisibility();
    updateSpotControlsEnabled();
}

void ASFloaterMyLights::updateSpotSectionVisibility()
{
    static const char* const SPOT_CONTROLS[] = {
        "ks_light_spot_label", "ks_light_spot", "ks_light_aim_joint_label", "ks_light_aim_joint",
        "ks_light_aim_yaw", "ks_light_aim_pitch", "ks_light_spot_fov", "ks_light_spot_focus",
        "ks_light_spot_ambiance", "ks_light_spot_texture_label", "ks_light_spot_texture" };

    const bool show = !ASLightRigRenderer::usesShaderBackend();
    for (const char* name : SPOT_CONTROLS)
    {
        getChild<LLView>(name)->setVisible(show);
    }

    // Keep the top edge in place: children follow left|top.
    const S32 height = show ? mFullHeight : mCollapsedHeight;
    LLRect rect = getRect();
    if (height > 0 && rect.getHeight() != height)
    {
        rect.mBottom = rect.mTop - height;
        setShape(rect);
    }
}

void ASFloaterMyLights::onBackgroundModeChanged()
{
    const std::string mode = mBackgroundCombo->getSelectedItemLabel();

    if (mode == "Normal Scene")
    {
        ASBackgroundIsolate::setActive(false, LLColor4::black);
        ASBackgroundIsolate::restoreAllHiddenDrawables();
        return;
    }

    ASBackgroundIsolate::setLightRigIds(getLightRigObjectIds());

    LLColor4 color(0.f, 0.f, 0.f, 1.f);
    if (mode == "All White")
    {
        color = LLColor4(1.f, 1.f, 1.f, 1.f);
    }
    else if (mode == "Custom")
    {
        color = mBackgroundColorSwatch->get();
    }
    ASBackgroundIsolate::setActive(true, color);
}

void ASFloaterMyLights::onBackgroundColorChanged()
{
    if (mBackgroundCombo->getSelectedItemLabel() != "Custom")
    {
        return;
    }
    ASBackgroundIsolate::setLightRigIds(getLightRigObjectIds());
    ASBackgroundIsolate::setActive(true, mBackgroundColorSwatch->get());
}

void ASFloaterMyLights::onShowOtherAvatarsChanged()
{
    gSavedSettings.setBOOL("ASLightRigShowOtherAvatars", mShowOtherAvatarsCheck->get());
    ASBackgroundIsolate::refreshHiddenDrawables();
}

void ASFloaterMyLights::onFreezeAnimationsChanged()
{
    set_all_animation_time_factors(mFreezeAnimationsCheck->get() ? 0.f : 1.f);
}

void ASFloaterMyLights::onBeaconToggled()
{
    gSavedSettings.setBOOL("ASRenderLightBeacon", mBeaconCheck->get());
}

void ASFloaterMyLights::onOpenPoser()
{
    LLFloaterReg::toggleInstance("fs_poser");
}

//
// Presets
//

std::string ASFloaterMyLights::getPresetDir() const
{
    std::string dir = gDirUtilp->getExpandedFilename(LL_PATH_USER_SETTINGS, PRESET_SUBDIR, "");
    LLFile::mkdir(dir);
    return dir;
}

void ASFloaterMyLights::onSavePreset()
{
    std::string name = mPresetNameEditor->getText();
    if (name.empty())
    {
        return;
    }

    const std::string filename = gDirUtilp->getExpandedFilename(LL_PATH_USER_SETTINGS, PRESET_SUBDIR, name + ".xml");
    saveLightsToFile(filename, mPresetRegionOnlyCheck->get());

    refreshPresetList();
    // <KS:KS> Update rig: the rig just saved is the one Update rig saves over
    mLoadedRigName = name;
    mLoadedRigRegionOnly = mPresetRegionOnlyCheck->get();
    const LLViewerRegion* region = gAgent.getRegion();
    mLoadedRigRegion = (mLoadedRigRegionOnly && region) ? region->getName() : std::string();
    mLoadedRigAdded = false;
    mLoadedRigs.clear();
    refreshUpdateRig();
    // </KS:KS>
}

void ASFloaterMyLights::onLoadPreset()
{
    const std::string name = mPresetCombo->getSelectedItemLabel();
    if (name.empty())
    {
        return;
    }

    const std::string filename = gDirUtilp->getExpandedFilename(LL_PATH_USER_SETTINGS, PRESET_SUBDIR, name + ".xml");
    // <KS:KS> Update rig: remember the rig and the form it was saved in; its name goes to the name box, so
    // Save preset saves as another rig from there
    const bool found = LLFile::isfile(filename);
    // </KS:KS>
    // <KS:KS> Rigs as groups: lights the rig file gives no rig belong to this rig
    // loadLightsFromFile(filename);
    loadLightsFromFile(filename, false, name);
    // </KS:KS>
    markDirty();
    // <KS:KS> Update rig
    if (found)
    {
        mLoadedRigName = name;
        mLoadedRigRegionOnly = mLastLoadRegionOnly;
        mLoadedRigRegion = mLastLoadRegion;
        mLoadedRigAdded = false;
        mLoadedRigs.clear();
        mPresetNameEditor->setText(name);
        refreshUpdateRig();
    }
    // </KS:KS>
}

// <KS:KS> Add rig: the rig chosen loaded on top of the lights. Lights of the rigs it brings are replaced (adding
// a rig again refreshes it); every other light stays. Update rig then saves only those rigs' lights back.
void ASFloaterMyLights::onAddRig()
{
    const std::string name = mPresetCombo->getSelectedItemLabel();
    if (name.empty())
    {
        return;
    }
    const std::string filename = gDirUtilp->getExpandedFilename(LL_PATH_USER_SETTINGS, PRESET_SUBDIR, name + ".xml");
    if (!LLFile::isfile(filename))
    {
        return;
    }
    loadLightsFromFile(filename, true, name);
    markDirty();
    mLoadedRigName = name;
    mLoadedRigRegionOnly = mLastLoadRegionOnly;
    mLoadedRigRegion = mLastLoadRegion;
    mLoadedRigAdded = true;
    mLoadedRigs = mLastLoadRigs;
    mPresetNameEditor->setText(name);
    refreshUpdateRig();
}

// Update light: the selected light's settings written into every saved rig holding a light of the same name
// (rig files keep no light ids, so the name is the light). Each rig keeps its own rig and rig switch for the
// light. A region-only rig holds its region's fixed lights, so it takes the light only while the light is fixed
// in that region.
void ASFloaterMyLights::onUpdateLight()
{
    const ASLightRig* light = getSelectedLight();
    if (!light || light->mName.empty())
    {
        return;
    }
    std::string updated;
    std::string skipped;
    LLDirIterator iter(getPresetDir(), "*.xml");
    std::string file_name;
    while (iter.next(file_name))
    {
        const std::string path = gDirUtilp->getExpandedFilename(LL_PATH_USER_SETTINGS, PRESET_SUBDIR, file_name);
        LLSD data;
        {
            llifstream file(path.c_str());
            if (!file.is_open())
            {
                continue;
            }
            LLSDSerialize::fromXMLDocument(data, file);
        }
        const bool region_only = data.isMap();
        LLSD& lights = region_only ? data["lights"] : data;
        bool holds = false;
        for (LLSD::Integer i = 0; i < lights.size(); ++i)
        {
            holds |= lights[i]["name"].asString() == light->mName;
        }
        const std::string rig = file_name.substr(0, file_name.rfind(".xml"));
        if (!holds)
        {
            continue;
        }
        if (region_only && !(light->isFixed() && light->mRegionName == data["region"].asString()))
        {
            skipped += (skipped.empty() ? "" : ", ") + rig;
            continue;
        }
        for (LLSD::Integer i = 0; i < lights.size(); ++i)
        {
            if (lights[i]["name"].asString() != light->mName)
            {
                continue;
            }
            LLSD replacement = light->toLLSD();
            replacement.erase("rig");
            replacement.erase("rig_on");
            if (lights[i].has("rig"))
            {
                replacement["rig"] = lights[i]["rig"];
            }
            if (lights[i].has("rig_on"))
            {
                replacement["rig_on"] = lights[i]["rig_on"];
            }
            lights[i] = replacement;
        }
        llofstream out(path.c_str());
        if (out.is_open())
        {
            LLSDSerialize::toPrettyXML(data, out);
            updated += (updated.empty() ? "" : ", ") + rig;
        }
    }

    std::string message = updated.empty()
        ? "No saved rig holds a light named \"" + light->mName + "\"."
        : "\"" + light->mName + "\" updated in: " + updated + ".";
    if (!skipped.empty())
    {
        message += " Not in " + skipped + ": those rigs hold one region's fixed lights, and this light is not fixed "
                   "there.";
    }
    LLSD args;
    args["MESSAGE"] = message;
    LLNotificationsUtil::add("GenericAlert", args);
}
// </KS:KS>

// <KS:KS> Update rig: saves the lights back over the rig last loaded or saved, in the form it had. A
// region-only rig holds one region's fixed lights, so it is updated only from that region.
void ASFloaterMyLights::onUpdateRig()
{
    if (mLoadedRigName.empty())
    {
        return;
    }
    if (mLoadedRigRegionOnly)
    {
        const LLViewerRegion* region = gAgent.getRegion();
        if (!region || region->getName() != mLoadedRigRegion)
        {
            LLSD args;
            args["MESSAGE"] = "The rig \"" + mLoadedRigName + "\" holds the fixed lights of " + mLoadedRigRegion +
                              " only. Update it from that region.";
            LLNotificationsUtil::add("GenericAlert", args);
            return;
        }
    }
    const std::string filename =
        gDirUtilp->getExpandedFilename(LL_PATH_USER_SETTINGS, PRESET_SUBDIR, mLoadedRigName + ".xml");
    // After an Add, only the lights of the rigs it brought; after a Load or Save, every light
    saveLightsToFile(filename, mLoadedRigRegionOnly, mLoadedRigAdded ? &mLoadedRigs : nullptr);
    refreshPresetList();
}

void ASFloaterMyLights::refreshUpdateRig()
{
    LLUICtrl* button = getChild<LLUICtrl>("ks_light_update_preset");
    button->setEnabled(!mLoadedRigName.empty());
    if (mLoadedRigName.empty())
    {
        button->setToolTip(std::string("Load, add or save a rig first. Update then saves the lights back over it."));
    }
    else
    {
        std::string rigs;
        for (const std::string& rig : mLoadedRigs)
        {
            rigs += (rigs.empty() ? "" : ", ") + (rig.empty() ? std::string("none") : rig);
        }
        button->setToolTip("Saves " + (mLoadedRigAdded ? "the lights of the rig" + std::string(mLoadedRigs.size() > 1 ? "s " : " ") + rigs
                                                       : std::string("the lights")) +
                           " back over the rig \"" + mLoadedRigName + "\"" +
                           (mLoadedRigRegionOnly ? ", this region's fixed lights only, as it was saved." : "."));
    }
}
// </KS:KS>

void ASFloaterMyLights::markDirty()
{
    mAutosaveDirty = true;
    mAutosaveTimer.reset();
}

// <KS:KS> Rigs as groups: rigs, when given, limits the save to the lights of those rigs
// void ASFloaterMyLights::saveLightsToFile(const std::string& filename, bool region_only) const
void ASFloaterMyLights::saveLightsToFile(const std::string& filename, bool region_only,
                                         const std::set<std::string>* rigs) const
// </KS:KS>
{
    // Full rig: an array of lights. Region-only: a map naming the region,
    // with just the fixed lights placed there.
    LLSD lights(LLSD::emptyArray());
    const LLViewerRegion* region = region_only ? gAgent.getRegion() : nullptr;
    if (region_only && !region)
    {
        return;
    }
    for (const auto& rig : mLights)
    {
        // <KS:KS> Rigs as groups
        if (rigs && !rigs->count(rig->mRig))
        {
            continue;
        }
        // </KS:KS>
        if (!region_only || rig->belongsToRegion(region))
        {
            lights.append(rig->toLLSD());
        }
    }

    LLSD data = lights;
    if (region_only)
    {
        data = LLSD::emptyMap();
        data["region"] = region->getName();
        data["grid"] = ASLightRig::currentGrid();
        data["lights"] = lights;
    }

    llofstream file(filename.c_str());
    if (file.is_open())
    {
        LLSDSerialize::toPrettyXML(data, file);
        file.close();
    }
}

// <KS:KS> Rigs as groups: add, and the rig the file's lights belong to when they name none
// void ASFloaterMyLights::loadLightsFromFile(const std::string& filename)
void ASFloaterMyLights::loadLightsFromFile(const std::string& filename, bool add, const std::string& rig_name)
// </KS:KS>
{
    if (!LLFile::isfile(filename))
    {
        return;
    }

    llifstream file(filename.c_str());
    LLSD data;
    LLSDSerialize::fromXMLDocument(data, file);
    file.close();

    // A region-only preset replaces just that region's fixed lights; a full
    // rig (array) replaces every light.
    const bool region_only = data.isMap();
    const std::string region_name = region_only ? data["region"].asString() : std::string();
    // <KS:KS> Update rig: the form of the file read, for onLoadPreset
    mLastLoadRegionOnly = region_only;
    mLastLoadRegion = region_name;
    // </KS:KS>
    // <KS:KS> Grid ids in lower case, as ASLightRig::currentGrid() gives them
    // const std::string grid = region_only ? data["grid"].asString() : std::string();
    std::string grid = region_only ? data["grid"].asString() : std::string();
    LLStringUtil::toLower(grid);
    // </KS:KS>
    const LLSD lights = region_only ? data["lights"] : data;

    // <KS:KS> Rigs as groups: the rigs the file brings (a light naming none belongs to rig_name). Add replaces
    // only the lights of those rigs; Load replaces as before.
    mLastLoadRigs.clear();
    for (LLSD::array_const_iterator it = lights.beginArray(); it != lights.endArray(); ++it)
    {
        mLastLoadRigs.insert((*it).has("rig") ? (*it)["rig"].asString() : rig_name);
    }
    // </KS:KS>
    for (auto it = mLights.begin(); it != mLights.end();)
    {
        // <KS:KS> Rigs as groups
        // const bool replace = !region_only ||
        //     ((*it)->isFixed() && (*it)->mRegionName == region_name && (*it)->mGrid == grid);
        const bool replace = add
            ? !(*it)->mRig.empty() && mLastLoadRigs.count((*it)->mRig) > 0
            : !region_only ||
              ((*it)->isFixed() && (*it)->mRegionName == region_name && (*it)->mGrid == grid);
        // </KS:KS>
        if (replace)
        {
            (*it)->destroy();
            it = mLights.erase(it);
        }
        else
        {
            ++it;
        }
    }
    mSelectedLightId.setNull();

    // <KS:KS> Rigs as groups: an Add selects among the lights it added
    const size_t first_loaded = add ? mLights.size() : 0;
    // </KS:KS>
    for (LLSD::array_const_iterator it = lights.beginArray(); it != lights.endArray(); ++it)
    {
        auto rig = std::make_unique<ASLightRig>();
        rig->fromLLSD(*it);
        // <KS:KS> Rigs as groups
        if (rig->mRig.empty())
        {
            rig->mRig = rig_name;
        }
        // </KS:KS>
        rig->setEnabled(mMasterEnabled);
        rig->create();       // no-op while a fixed light's region is unloaded
        rig->updateTransform();
        mLights.push_back(std::move(rig));
    }

    // Select the first light that the list filter shows.
    // <KS:KS> Rigs as groups: after an Add, the first one it added
    // for (const auto& rig : mLights)
    for (size_t i = first_loaded; i < mLights.size(); ++i)
    // </KS:KS>
    {
        // <KS:KS>
        const auto& rig = mLights[i];
        // </KS:KS>
        if (isListed(rig.get()))
        {
            mSelectedLightId = rig->mId;
            break;
        }
    }
    rebuildList();
    refreshControlsFromSelectedLight();
}

std::string ASFloaterMyLights::getAutosaveFilename() const
{
    return gDirUtilp->getExpandedFilename(LL_PATH_PER_SL_ACCOUNT, "as_my_lights_autosave.xml");
}

void ASFloaterMyLights::refreshPresetList()
{
    mPresetCombo->removeall();

    const std::string dir = getPresetDir();
    LLDirIterator iter(dir, "*.xml");
    std::string filename;
    while (iter.next(filename))
    {
        std::string name = filename;
        std::string::size_type ext = name.rfind(".xml");
        if (ext != std::string::npos)
        {
            name = name.substr(0, ext);
        }
        mPresetCombo->add(name);
    }
}
