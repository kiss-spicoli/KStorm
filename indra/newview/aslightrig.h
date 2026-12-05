/**
 * @file aslightrig.h
 * @author chanayane@firestorm
 * @brief A single viewer-local, self-only light source used by the AyaneStorm
 *        self-lighting floater. Not sent to the server, not in inventory, not
 *        visible to other viewers.
 */

#ifndef AS_LIGHTRIG_H
#define AS_LIGHTRIG_H

#include "llvovolume.h"
#include "v3color.h"
#include "v3dmath.h"
#include "lluuid.h"
#include "v3math.h"
#include "llquaternion.h"
#include "llsd.h"

class LLViewerRegion;

// One local light: its placement (following an avatar joint, or fixed at a
// world position), its light parameters, and the live viewer object that
// actually emits the light.
class ASLightRig
{
public:
    // Follow: placed relative to an avatar joint every frame ("worn").
    // Fixed: stays at mPositionGlobal in its home region (mRegionName on
    // mGrid); dormant -- no object, no light -- while that region is not
    // loaded, and recreated when it is again.
    enum Placement
    {
        PLACEMENT_FOLLOW = 0,
        PLACEMENT_FIXED = 1
    };

    ASLightRig();
    ~ASLightRig();

    // Creates the underlying local-only LLVOVolume and applies current params.
    // No-op if already created, in the shader backend, or while dormant.
    void create();

    // Marks the underlying object dead and releases it. Safe to call multiple times.
    void destroy();

    bool isCreated() const { return mObject.notNull(); }

    // Object id of the live viewer object, so isolate-background mode can
    // recognize and skip our own light-rig objects while hiding everything
    // else. Returns a null id if not created.
    LLUUID getObjectId() const;

    // Current world position of the live object, for beacon rendering.
    // Also available in the shader backend, which has no live object.
    LLVector3 getObjectPositionAgent() const;

    // Unit direction a spot light projects along (agent frame), for beacon
    // rendering. Only meaningful while mSpot is set; computed every
    // updateTransform() from the aim joint plus the yaw/pitch offsets.
    LLVector3 getAimDirection() const { return mAimDirection; }

    // Follow: recomputes the position from the anchor joint's current world
    // transform plus mDistance/mHeight/mAzimuth. Fixed: converts
    // mPositionGlobal to agent space, or goes dormant if the home region is
    // not loaded. Pushes the result to the live object, recreating it in the
    // right region when needed. Called every idle tick by the owning floater
    // for every rig in its list.
    void updateTransform();

    // Pushes mIntensity/mRadius/mFalloff/mColor to the live LLVOVolume light
    // setters. Safe to call before create() (values are just cached).
    void applyParams();

    // Master switch state, set by the floater for every light.
    void setEnabled(bool enabled);
    // Per-light on/off, saved with the light. Independent of the master.
    void setLightOn(bool on);
    bool isLightOn() const { return mLightOn; }
    // <KS:KS> Rig switch: every light of a rig (mRig) on or off together, saved with the light. Independent of
    // the light's own switch, so a light switched off stays off when its rig comes back on.
    void setRigOn(bool on);
    bool isRigOn() const { return mRigOn; }
    // True when the light should emit: master on, this light on and its rig on.
    // bool isEnabled() const { return mEnabled && mLightOn; }
    bool isEnabled() const { return mEnabled && mLightOn && mRigOn; }
    // </KS:KS>

    // Placement
    bool isFixed() const { return mPlacement == PLACEMENT_FIXED; }
    // Fixed light whose home region is not currently loaded.
    bool isDormant() const { return mDormant; }
    // Fixes the light at a global position (its base location), binding it
    // to the loaded region that contains it (this also revives a dormant
    // light in a new region) and resetting the offset to zero. Returns false
    // and changes nothing if no loaded region contains pos.
    bool placeAt(const LLVector3d& pos_global);
    // Switches to Fixed at the light's current position, or at fallback_global
    // if the light has never been positioned (e.g. created while disabled).
    bool makeFixedHere(const LLVector3d& fallback_global);
    void makeFollow();
    // <KS:KS> Fixed aim
    // True for a fixed spotlight whose aim is fixed too: it points along
    // mAimHeading/mAimElevation instead of at mAimJoint.
    bool usesFixedAim() const { return isFixed() && mSpot && mAimFixed; }
    // Fixes the aim along the current aim direction, so the beam does not
    // jump when the aim is fixed.
    void fixAimHere();
    // </KS:KS>
    // Offset of a fixed light from its base location, in world axes,
    // clamped to +/- MAX_FIXED_OFFSET meters per axis. The home region stays
    // the base location's region.
    void setFixedOffset(const LLVector3& offset);
    static constexpr F32 MAX_FIXED_OFFSET = 10.f;
    // Fixed light whose home region is region (same name, same grid).
    bool belongsToRegion(const LLViewerRegion* region) const;

    // Identifier of the grid currently logged in to.
    static std::string currentGrid();

    LLSD toLLSD() const;
    void fromLLSD(const LLSD& data);

    LLUUID mId;
    std::string mName;
    // <KS:KS> The rig this light belongs to (empty: none): given by Load or Add rig, or typed in the Rig box.
    // Lights sharing it are switched together by Rig on, and Add rig replaces them.
    std::string mRig;
    // </KS:KS>
    std::string mAnchorJoint;   // e.g. "mChest", "mHead", "mPelvis"
    F32 mDistance;              // meters, along the joint's forward axis
    F32 mHeight;                // meters, along the joint's up axis
    F32 mAzimuth;                // degrees, around the joint (0 = front)
    F32 mIntensity;
    F32 mRadius;
    F32 mFalloff;
    LLColor3 mColor;
    // Brightness multiplier on top of mIntensity, MIN_BOOST-MAX_BOOST.
    // LLLightParams caps intensity at 1, so the boost is applied at render
    // time (ASLightRigRenderer::getLightBoost()), not through the object.
    F32 mBoost;
    static constexpr F32 MIN_BOOST = 1.f;
    static constexpr F32 MAX_BOOST = 4.f;

    // Spot light (LLVOVolume backend only; the shader backend stays point).
    // A spot is a light with a projector image: it projects along the
    // object's -Z axis, which updateTransform() aims at mAimJoint.
    bool mSpot;
    std::string mAimJoint;      // joint the spot aims at, e.g. "mNeck"
    F32 mAimYaw;                // degrees, positive turns the aim left
    F32 mAimPitch;              // degrees, positive turns the aim up
    F32 mSpotFOV;               // radians, as LLLightImageParams
    F32 mSpotFocus;
    F32 mSpotAmbiance;
    LLUUID mSpotTexture;        // projector image; null = plain white
    // Dark spot: darkens its cone instead of lighting it (KSDarkLight).
    // Applied at render time like mBoost; the object stays an ordinary spot.
    bool mDark;
    // <KS:KS> Fixed aim (used only by a fixed spot, see usesFixedAim()):
    // a world direction, so the beam stays put as the avatar moves.
    bool mAimFixed;
    F32 mAimHeading;            // degrees, compass: 0 = north, 90 = east
    F32 mAimElevation;          // degrees, -90 = straight down, 90 = straight up
    // </KS:KS>

    // Fixed placement (meaningful when mPlacement == PLACEMENT_FIXED)
    Placement mPlacement;
    LLVector3d mPositionGlobal; // base location, set by placement
    LLVector3 mFixedOffset;     // meters from the base location, world axes
    std::string mRegionName;    // home region (the base's), shown while dormant
    std::string mGrid;          // grid the position belongs to

private:
    // Rotation whose -Z axis points from mPositionAgent at the aim joint
    // (or at fallback_target if that joint is missing), with the yaw/pitch
    // offsets applied in the light's own frame. With a fixed aim, it points
    // along mAimHeading/mAimElevation instead.
    LLQuaternion computeSpotRotation(const LLVector3& fallback_target);

    // Loaded region the light lives in: the agent's region when following,
    // the home region when fixed (null while dormant).
    LLViewerRegion* getTargetRegion() const;
    LLViewerRegion* getHomeRegion() const;
    // Base location plus offset.
    LLVector3d getFixedPositionGlobal() const;

    bool mEnabled;              // master switch
    bool mLightOn;              // per-light switch
    // <KS:KS> Rig switch
    bool mRigOn = true;
    // </KS:KS>
    bool mDormant;
    bool mPositioned;           // mPositionAgent has been computed at least once
    // Cached independently of mObject so shader-only lights and beacons use
    // the same position without creating viewer geometry.
    LLVector3 mPositionAgent;
    LLVector3 mAimDirection;
    LLPointer<LLVOVolume> mObject;
};

#endif // AS_LIGHTRIG_H
