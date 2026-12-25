#include <FpsGorePlugin/FpsGorePCH.h>

#include <Core/WorldSerializer/WorldReader.h>
#include <Core/WorldSerializer/WorldWriter.h>
#include <FpsGorePlugin/FpsGoreComponent.h>
#include <FpsPlugin/Core/FpsMessages.h>
#include <FpsPlugin/Core/FpsWorldModule.h>
#include <FpsPlugin/Damage/FpsDamage.h>
#include <FpsPlugin/Damage/FpsHealthComponent.h>
#include <FpsPlugin/Items/FpsInventoryComponent.h>
#include <FpsPlugin/Weapons/FpsWeaponComponent.h>
#include <GameEngine/Animation/Skeletal/JointAttachmentComponent.h>
#include <GameEngine/Messages/DamageMessage.h>
#include <GorePlugin/Components/GoreComponent.h>

// clang-format off
PL_BEGIN_COMPONENT_TYPE(plFpsGoreComponent, 1, plComponentMode::Static)
{
  PL_BEGIN_PROPERTIES
  {
    PL_ACCESSOR_PROPERTY("Cuts", GetCutsFile, SetCutsFile)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_CustomData", "plFpsGoreCuts"), new plDefaultValueAttribute("{ 9d3f6c2a-51b7-4e08-8f64-c7a20be1d935 }")),
    PL_MEMBER_PROPERTY("DropsWeapon", m_bDropsWeapon)->AddAttributes(new plDefaultValueAttribute(true)),
  }
  PL_END_PROPERTIES;
  PL_BEGIN_MESSAGEHANDLERS
  {
    PL_MESSAGE_HANDLER(plMsgDamage, OnMsgDamage),
    PL_MESSAGE_HANDLER(plMsgFpsDamage, OnMsgFpsDamage),
    PL_MESSAGE_HANDLER(plMsgFpsDamaged, OnMsgFpsDamaged),
    PL_MESSAGE_HANDLER(plMsgFpsDied, OnMsgFpsDied),
    PL_MESSAGE_HANDLER(plMsgFpsRevived, OnMsgFpsRevived),
    PL_MESSAGE_HANDLER(plMsgGoreLimbLost, OnMsgGoreLimbLost),
    PL_MESSAGE_HANDLER(plMsgGoreLimbsRestored, OnMsgGoreLimbsRestored),
  }
  PL_END_MESSAGEHANDLERS;
  PL_BEGIN_ATTRIBUTES
  {
    new plCategoryAttribute("Gameplay/FPS"),
  }
  PL_END_ATTRIBUTES;
}
PL_END_COMPONENT_TYPE;
// clang-format on

namespace
{
  /// Assets/FpsGore/FpsGoreCuts.plCustomDataAsset
  constexpr const char* s_szFpsGoreDefaultCuts = "{ 9d3f6c2a-51b7-4e08-8f64-c7a20be1d935 }";

  /// The joint that an object is attached to, itself or with one of its parents. Empty when it isn't attached to any.
  plStringView GetFpsGoreAttachedJoint(const plGameObject* pObject)
  {
    for (; pObject != nullptr; pObject = pObject->GetParent())
    {
      const plJointAttachmentComponent* pAttachment = nullptr;
      if (pObject->TryGetComponentOfBaseType(pAttachment))
        return pAttachment->GetJointName();
    }
    return {};
  }
} // namespace

plFpsGoreComponent::plFpsGoreComponent()
{
  m_hCuts = plResourceManager::LoadResource<plFpsGoreCutsResource>(s_szFpsGoreDefaultCuts);
}

plFpsGoreComponent::~plFpsGoreComponent() = default;

void plFpsGoreComponent::SerializeComponent(plWorldWriter& inout_stream) const
{
  SUPER::SerializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();

  s << m_hCuts;
  s << m_bDropsWeapon;
}

void plFpsGoreComponent::DeserializeComponent(plWorldReader& inout_stream)
{
  SUPER::DeserializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();

  s >> m_hCuts;
  s >> m_bDropsWeapon;
}

void plFpsGoreComponent::OnSimulationStarted()
{
  SUPER::OnSimulationStarted();

  plFpsHealthComponent* pHealth = nullptr;
  if (!GetOwner()->TryGetComponentOfBaseType(pHealth))
    plLog::Warning("FPS Gore on '{}' does nothing: it has to be on the object with the FPS Health.", GetOwner()->GetName());

  plGoreComponent* pGore = nullptr;
  if (!GetOwner()->TryGetComponentOfBaseType(pGore))
    plGoreComponent::CreateComponent(GetOwner(), pGore);

  // the health decides which hits count
  pGore->SetWoundsFromDamage(false);
  ShareGore(*pGore);
  m_hGore = pGore->GetHandle();

  // found now, because a weapon in a hand leaves with the arm
  if (const plFpsWeaponComponent* pWeapon = plFpsUtils::FindComponentInChildren<plFpsWeaponComponent>(GetOwner()))
    m_hWeapon = pWeapon->GetHandle();
}

//////////////////////////////////////////////////////////////////////////
// hits

void plFpsGoreComponent::OnMsgDamage(plMsgDamage& ref_msg)
{
  Attack attack;
  attack.m_vPosition = ref_msg.m_vGlobalPosition;
  attack.m_vDirection = ref_msg.m_vImpactDirection;
  attack.m_sHitObjectName = ref_msg.m_sHitObjectName;
  attack.m_fDamage = static_cast<float>(ref_msg.m_fDamage);
  OnAttack(attack);
}

void plFpsGoreComponent::OnMsgFpsDamage(plMsgFpsDamage& ref_msg)
{
  // falling and drowning don't cut
  if (ref_msg.m_bBypassArmor)
    return;

  Attack attack;
  attack.m_vPosition = ref_msg.m_vGlobalPosition;
  attack.m_vDirection = ref_msg.m_vImpactDirection;
  attack.m_sDamageType = ref_msg.m_sDamageType;
  attack.m_sHitObjectName = ref_msg.m_sHitObjectName;
  attack.m_fDamage = ref_msg.m_fDamage * plFpsDamage::ComputeFalloff(ref_msg.m_fDistance, ref_msg.m_fFalloffStart, ref_msg.m_fFalloffEnd, ref_msg.m_fFalloffMinFraction);
  attack.m_fRange = ref_msg.m_fDistance > 0.0f ? ref_msg.m_fDistance : -1.0f; // explosions leave it at zero
  OnAttack(attack);
}

void plFpsGoreComponent::OnAttack(const Attack& attack)
{
  if (attack.m_vPosition.IsZero() || attack.m_vDirection.IsZero())
    return;

  const plTime now = GetWorld()->GetClock().GetAccumulatedTime();
  if (m_ResultTime == now && m_Result.m_vPosition == attack.m_vPosition)
  {
    m_ResultTime = plTime::MakeFromSeconds(-1);
    Wound(attack, m_Result.m_fDamage);
    return;
  }

  // the health takes nothing any more, and plGoreRules decides whether a dead body can be hurt
  const plFpsHealthComponent* pHealth = nullptr;
  if (GetOwner()->TryGetComponentOfBaseType(pHealth) && pHealth->IsDead())
  {
    Wound(attack, attack.m_fDamage);
    return;
  }

  m_Attack = attack;
  m_AttackTime = now;
}

void plFpsGoreComponent::OnMsgFpsDamaged(plMsgFpsDamaged& ref_msg)
{
  if (ref_msg.m_fHealthDamage <= 0.0f)
    return;

  const plTime now = GetWorld()->GetClock().GetAccumulatedTime();
  if (m_AttackTime == now && m_Attack.m_vPosition == ref_msg.m_vGlobalPosition)
  {
    m_AttackTime = plTime::MakeFromSeconds(-1);
    Wound(m_Attack, ref_msg.m_fHealthDamage);
    return;
  }

  m_Result.m_vPosition = ref_msg.m_vGlobalPosition;
  m_Result.m_fDamage = ref_msg.m_fHealthDamage;
  m_ResultTime = now;
}

void plFpsGoreComponent::Wound(const Attack& attack, float fDamage)
{
  if (fDamage <= 0.0f)
    return;

  plMsgGoreHit hit;
  hit.m_vPosition = attack.m_vPosition;
  hit.m_vDirection = attack.m_vDirection.GetNormalized();
  hit.SetSizeFromDamage(fDamage);

  if (m_hCuts.IsValid())
  {
    plResourceLock<plFpsGoreCutsResource> pCuts(m_hCuts, plResourceAcquireMode::BlockTillLoaded_NeverFail);
    const plFpsGoreCuts* pData = pCuts.GetAcquireResult() == plResourceAcquireResult::Final ? pCuts->GetData() : nullptr;

    if (const plFpsGoreCut* pCut = pData != nullptr ? pData->Find(attack.m_sDamageType) : nullptr)
    {
      const float fRandom = static_cast<float>(GetWorld()->GetRandomNumberGenerator().DoubleMinMax(-1.0, 1.0));
      hit = pCut->MakeHit(hit.m_vPosition, hit.m_vDirection, fDamage, fRandom);
    }
  }

  hit.m_sHitObjectName = attack.m_sHitObjectName;
  hit.m_fRange = attack.m_fRange;

  // the game may have gone online since the start
  if (plGoreComponent* pGore = GetGore())
    ShareGore(*pGore);

  GetOwner()->SendMessage(hit);
}

void plFpsGoreComponent::ShareGore(plGoreComponent& ref_gore)
{
  const plFpsWorldModule* pModule = GetWorld()->GetModule<plFpsWorldModule>();
  ref_gore.SetShared(pModule != nullptr && pModule->m_AuthorityDelegate.IsValid());
}

//////////////////////////////////////////////////////////////////////////
// life and death

void plFpsGoreComponent::OnMsgFpsDied(plMsgFpsDied& ref_msg)
{
  if (plGoreComponent* pGore = GetGore())
    pGore->SetDead(true);
}

void plFpsGoreComponent::OnMsgFpsRevived(plMsgFpsRevived& ref_msg)
{
  // gives the weapon's object back first
  if (plGoreComponent* pGore = GetGore())
    pGore->Reset();

  Rearm();
}

/// On the machines of the other players only the gore state tells that the character is well again.
void plFpsGoreComponent::OnMsgGoreLimbsRestored(plMsgGoreLimbsRestored& ref_msg)
{
  Rearm();
}

//////////////////////////////////////////////////////////////////////////
// weapons

void plFpsGoreComponent::OnMsgGoreLimbLost(plMsgGoreLimbLost& ref_msg)
{
  if (ref_msg.m_Limb != plGoreLimbType::Arm)
    return;

  // an upper arm that follows its forearm is no second arm
  if (!ref_msg.m_bWasStump)
    ++m_uiLostArms;

  if (!m_bDropsWeapon || m_bUnarmed)
    return;

  const plGoreComponent* pGore = GetGore();
  const plFpsWeaponComponent* pWeapon = GetWeapon();
  if (pGore == nullptr || pWeapon == nullptr)
    return;

  const plStringView sJoint = GetFpsGoreAttachedJoint(pWeapon->GetOwner());

  // a weapon that is not in a hand, like that of a first-person player, can still be used with the other arm
  if (m_uiLostArms >= 2 || (!sJoint.IsEmpty() && pGore->HasLostLimb(sJoint)))
    Disarm();
  else if (sJoint.IsEmpty() && !ref_msg.m_bWasStump)
    DropWeapon();
}

void plFpsGoreComponent::DropWeapon()
{
  if (plFpsInventoryComponent* pInventory = GetInventory())
  {
    pInventory->DropCurrentWeapon();
    return;
  }

  plFpsWeaponComponent* pWeapon = GetWeapon();
  if (pWeapon == nullptr || !pWeapon->GetWeaponData().IsValid())
    return;

  // there is nothing to pick up again, so it comes back with the arms
  m_hOldWeapon = pWeapon->GetWeaponData();
  pWeapon->Holster();
}

void plFpsGoreComponent::Disarm()
{
  plFpsWeaponComponent* pWeapon = GetWeapon();

  // back from the loose limb before it is dropped, because the inventory looks for it below the character
  if (plGoreComponent* pGore = GetGore())
    pGore->TakeBackAttachment(*pWeapon->GetOwner());

  DropWeapon();
  pWeapon->Holster();
  pWeapon->SetActiveFlag(false);
  m_bUnarmed = true;
}

void plFpsGoreComponent::Rearm()
{
  const plFpsWeaponDataResourceHandle hOldWeapon = m_hOldWeapon;
  const bool bNeedsWeapon = m_bUnarmed || hOldWeapon.IsValid();

  m_uiLostArms = 0;
  m_bUnarmed = false;
  m_hOldWeapon.Invalidate();

  if (!bNeedsWeapon)
    return;

  plFpsWeaponComponent* pWeapon = GetWeapon();
  if (pWeapon == nullptr)
    return;

  pWeapon->SetActiveFlag(true);

  // what is left in the inventory, or the same weapon as before for a character without one
  if (const plFpsInventoryComponent* pInventory = GetInventory())
  {
    const plInt32 iCurrent = pInventory->GetCurrentWeaponIndex();
    const plStringView sWeapon = iCurrent >= 0 ? pInventory->GetWeaponDataFile(iCurrent) : plStringView();
    if (!sWeapon.IsEmpty())
      pWeapon->Equip(plResourceManager::LoadResource<plFpsWeaponDataResource>(sWeapon));
  }
  else if (hOldWeapon.IsValid())
  {
    pWeapon->Equip(hOldWeapon);
  }
}

//////////////////////////////////////////////////////////////////////////

plGoreComponent* plFpsGoreComponent::GetGore()
{
  plGoreComponent* pGore = nullptr;
  return GetWorld()->TryGetComponent(m_hGore, pGore) ? pGore : nullptr;
}

plFpsWeaponComponent* plFpsGoreComponent::GetWeapon()
{
  plFpsWeaponComponent* pWeapon = nullptr;
  return GetWorld()->TryGetComponent(m_hWeapon, pWeapon) ? pWeapon : nullptr;
}

plFpsInventoryComponent* plFpsGoreComponent::GetInventory()
{
  return plFpsUtils::FindComponentInChildren<plFpsInventoryComponent>(GetOwner());
}
