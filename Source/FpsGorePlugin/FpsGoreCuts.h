#pragma once

#include <FpsGorePlugin/FpsGoreDLL.h>

#include <Core/Utils/CustomData.h>
#include <Foundation/Math/Angle.h>
#include <GorePlugin/GoreMessages.h>

/// \brief The wound that one damage type makes.
struct PL_FPSGOREPLUGIN_DLL plFpsGoreCut
{
  plString m_sDamageType; ///< A Damage Type asset (plFpsDamageType), or the name a weapon gives instead of one.

  plEnum<plGoreWoundKind> m_Kind;
  float m_fWidth = 0.05f; ///< metres
  float m_fLength = 0.0f; ///< metres, along the blade. Zero for a round wound.
  float m_fDepth = 0.05f; ///< metres

  float m_fAtDamage = 0.0f;   ///< The damage that makes a wound of this size. Zero: always this size.
  float m_fBoneDamage = 0.0f; ///< Goes through bone from this damage on. Zero: never.

  plAngle m_BladeAngle;         ///< From level.
  plAngle m_BladeAngleVariance;

  /// \brief The wound of one hit. \a fRandom is in [-1, 1] and turns the blade.
  plMsgGoreHit MakeHit(const plVec3& vPosition, const plVec3& vDirection, float fDamage, float fRandom) const;
};

PL_DECLARE_REFLECTABLE_TYPE(PL_FPSGOREPLUGIN_DLL, plFpsGoreCut);

/// \brief The wounds of all damage types of a game. Created in the editor as a Custom Data asset of type plFpsGoreCuts.
class PL_FPSGOREPLUGIN_DLL plFpsGoreCuts : public plCustomData
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsGoreCuts, plCustomData);

public:
  plDynamicArray<plFpsGoreCut> m_Cuts;

  /// \brief The entry for a damage type, or nullptr.
  const plFpsGoreCut* Find(plStringView sDamageType) const;
};

// Written out because the macro has no DLL export parameter, and game plugins load this resource too.
class PL_FPSGOREPLUGIN_DLL plFpsGoreCutsResource : public plCustomDataResource<plFpsGoreCuts>
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsGoreCutsResource, plCustomDataResource<plFpsGoreCuts>);
  PL_RESOURCE_DECLARE_COMMON_CODE(plFpsGoreCutsResource);
};

using plFpsGoreCutsResourceHandle = plTypedResourceHandle<plFpsGoreCutsResource>;
