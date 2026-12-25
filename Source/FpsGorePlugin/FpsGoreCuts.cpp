#include <FpsGorePlugin/FpsGorePCH.h>

#include <FpsGorePlugin/FpsGoreCuts.h>

// clang-format off
PL_BEGIN_STATIC_REFLECTED_TYPE(plFpsGoreCut, plNoBase, 1, plRTTIDefaultAllocator<plFpsGoreCut>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("DamageType", m_sDamageType)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_CustomData", "plFpsDamageType")),
    PL_ENUM_MEMBER_PROPERTY("Kind", plGoreWoundKind, m_Kind),
    PL_MEMBER_PROPERTY("Width", m_fWidth)->AddAttributes(new plDefaultValueAttribute(0.05f), new plClampValueAttribute(0.005f, 0.5f), new plSuffixAttribute(" m")),
    PL_MEMBER_PROPERTY("Length", m_fLength)->AddAttributes(new plClampValueAttribute(0.0f, 1.0f), new plSuffixAttribute(" m")),
    PL_MEMBER_PROPERTY("Depth", m_fDepth)->AddAttributes(new plDefaultValueAttribute(0.05f), new plClampValueAttribute(0.005f, 1.0f), new plSuffixAttribute(" m")),
    PL_MEMBER_PROPERTY("AtDamage", m_fAtDamage)->AddAttributes(new plClampValueAttribute(0.0f, plVariant())),
    PL_MEMBER_PROPERTY("BoneDamage", m_fBoneDamage)->AddAttributes(new plClampValueAttribute(0.0f, plVariant())),
    PL_MEMBER_PROPERTY("BladeAngle", m_BladeAngle)->AddAttributes(new plClampValueAttribute(plAngle::MakeFromDegree(-90.0f), plAngle::MakeFromDegree(90.0f))),
    PL_MEMBER_PROPERTY("BladeAngleVariance", m_BladeAngleVariance)->AddAttributes(new plClampValueAttribute(plAngle(), plAngle::MakeFromDegree(90.0f))),
  }
  PL_END_PROPERTIES;
}
PL_END_STATIC_REFLECTED_TYPE;

PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsGoreCuts, 1, plRTTIDefaultAllocator<plFpsGoreCuts>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_ARRAY_MEMBER_PROPERTY("Cuts", m_Cuts),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;
// clang-format on

PL_DEFINE_CUSTOM_DATA_RESOURCE(plFpsGoreCuts);

namespace
{
  /// A direction across vDirection: level at zero degrees, upright at 90.
  plVec3 GetFpsGoreBlade(const plVec3& vDirection, plAngle angle)
  {
    plVec3 vLevel = plVec3::MakeAxisZ().CrossRH(vDirection);
    if (vLevel.NormalizeIfNotZero(plVec3::MakeAxisY()).Failed())
      return vLevel;

    const plVec3 vUpright = vDirection.CrossRH(vLevel);
    return vLevel * plMath::Cos(angle) + vUpright * plMath::Sin(angle);
  }
} // namespace

plMsgGoreHit plFpsGoreCut::MakeHit(const plVec3& vPosition, const plVec3& vDirection, float fDamage, float fRandom) const
{
  // the area of a wound follows the damage
  const float fScale = m_fAtDamage > 0.0f ? plMath::Clamp(plMath::Sqrt(plMath::Max(fDamage, 0.0f) / m_fAtDamage), 0.5f, 2.0f) : 1.0f;

  plMsgGoreHit hit;
  hit.m_vPosition = vPosition;
  hit.m_vDirection = vDirection;
  hit.m_Kind = m_Kind;
  hit.m_fWidth = m_fWidth * fScale;
  hit.m_fLength = m_fLength * fScale;
  hit.m_fDepth = m_fDepth * fScale;
  hit.m_bBreaksBone = m_fBoneDamage > 0.0f && fDamage >= m_fBoneDamage;

  if (m_fLength > 0.0f)
    hit.m_vBlade = GetFpsGoreBlade(vDirection, m_BladeAngle + m_BladeAngleVariance * fRandom);

  return hit;
}

const plFpsGoreCut* plFpsGoreCuts::Find(plStringView sDamageType) const
{
  if (sDamageType.IsEmpty())
    return nullptr;

  for (const plFpsGoreCut& cut : m_Cuts)
  {
    if (cut.m_sDamageType == sDamageType)
      return &cut;
  }
  return nullptr;
}
