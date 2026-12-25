#include <FpsGoreTest/FpsGoreTestPCH.h>

#include <Core/ResourceManager/ResourceManager.h>
#include <Core/World/World.h>
#include <Foundation/Configuration/Startup.h>
#include <Foundation/IO/FileSystem/DataDirTypeFolder.h>
#include <Foundation/IO/FileSystem/FileSystem.h>
#include <Foundation/IO/FileSystem/FileWriter.h>
#include <Foundation/IO/OSFile.h>
#include <Foundation/Serialization/AbstractObjectGraph.h>
#include <Foundation/Serialization/BinarySerializer.h>
#include <Foundation/Serialization/RttiConverter.h>
#include <Foundation/System/CrashHandler.h>
#include <Foundation/Utilities/AssetFileHeader.h>
#include <FpsGorePlugin/FpsGoreComponent.h>
#include <FpsPlugin/Core/FpsMessages.h>
#include <FpsPlugin/Core/FpsWorldModule.h>
#include <FpsPlugin/Damage/FpsHealthComponent.h>
#include <FpsPlugin/Items/FpsInventoryComponent.h>
#include <FpsPlugin/Weapons/FpsWeaponComponent.h>
#include <GameEngine/Messages/DamageMessage.h>
#include <GorePlugin/Components/GoreComponent.h>

#include <cstdio>
#include <cstdlib>

// Headless checks: which hits leave wounds and in which size, and what happens to the weapon when an arm is lost.
// Prints one line per check and returns the number of failures.

//////////////////////////////////////////////////////////////////////////

using plTestWoundListComponentManager = plComponentManager<class plTestWoundListComponent>;

/// Remembers the wounds that a character gets.
class plTestWoundListComponent : public plComponent
{
  PL_DECLARE_COMPONENT_TYPE(plTestWoundListComponent, plComponent, plTestWoundListComponentManager);

public:
  plDynamicArray<plMsgGoreHit> m_Wounds;

private:
  void OnMsgGoreHit(plMsgGoreHit& ref_msg) { m_Wounds.PushBack(ref_msg); }
};

// clang-format off
PL_BEGIN_COMPONENT_TYPE(plTestWoundListComponent, 1, plComponentMode::Static)
{
  PL_BEGIN_MESSAGEHANDLERS
  {
    PL_MESSAGE_HANDLER(plMsgGoreHit, OnMsgGoreHit),
  }
  PL_END_MESSAGEHANDLERS;
}
PL_END_COMPONENT_TYPE;
// clang-format on

//////////////////////////////////////////////////////////////////////////

namespace
{
  plUInt32 s_uiFailures = 0;
  plUInt32 s_uiChecks = 0;

  void Check(bool bOk, const char* szWhat, double fValue = 0.0)
  {
    ++s_uiChecks;
    s_uiFailures += bOk ? 0 : 1;
    std::printf("%s  %s (%.4f)\n", bOk ? "PASS" : "FAIL", szWhat, fValue);
  }

  bool PrintAssertAndExit(const char* szSourceFile, plUInt32 uiLine, const char* szFunction, const char* szExpression, const char* szAssertMsg)
  {
    std::printf("ASSERT  %s\n  %s\n  %s(%u) %s\n", szExpression, szAssertMsg, szSourceFile, uiLine, szFunction);
    std::exit(1);
  }

  plResult MountTempFolder()
  {
    plFileSystem::RegisterDataDirectoryFactory(plDataDirectory::FolderType::Factory);

    const plString sTemp = plOSFile::GetTempDataFolder("FpsGoreTest");
    PL_SUCCEED_OR_RETURN(plOSFile::CreateDirectoryStructure(sTemp));
    return plFileSystem::AddDataDirectory(sTemp, "FpsGoreTest", "fpsgoretest", plDataDirUsage::AllowWrites);
  }

  plFpsGoreCutsResourceHandle CreateCuts()
  {
    plFpsGoreCuts cuts;

    plFpsGoreCut& sword = cuts.m_Cuts.ExpandAndGetRef();
    sword.m_sDamageType = "Sword";
    sword.m_Kind = plGoreWoundKind::Blade;
    sword.m_fWidth = 0.02f;
    sword.m_fLength = 0.30f;
    sword.m_fDepth = 0.15f;
    sword.m_fAtDamage = 40.0f;
    sword.m_fBoneDamage = 60.0f;

    plAbstractObjectGraph graph;
    plRttiConverterContext context;
    plRttiConverterWriter writer(&graph, &context, true, true);
    context.RegisterObject(plUuid::MakeUuid(), plGetStaticRTTI<plFpsGoreCuts>(), &cuts);
    writer.AddObjectToGraph(&cuts, "root");

    plFileWriter file;
    if (file.Open(":fpsgoretest/Test.plFpsGoreCuts").Failed())
      return {};

    plAssetFileHeader header;
    header.Write(file).IgnoreResult();
    plAbstractGraphBinarySerializer::Write(file, &graph);
    file.Close();

    return plResourceManager::LoadResource<plFpsGoreCutsResource>("Test.plFpsGoreCuts");
  }

  //////////////////////////////////////////////////////////////////////////

  void TestCutSizes()
  {
    const plVec3 vForward(1, 0, 0);

    plFpsGoreCut cut;
    cut.m_fWidth = 0.02f;
    cut.m_fLength = 0.20f;
    cut.m_fDepth = 0.10f;
    cut.m_fBoneDamage = 50.0f;

    plMsgGoreHit hit = cut.MakeHit(plVec3(1, 2, 3), vForward, 10.0f, 0.0f);
    Check(hit.m_fWidth == 0.02f && hit.m_fLength == 0.20f && hit.m_fDepth == 0.10f, "cuts: without At Damage the size is always the same");
    Check(!hit.m_bBreaksBone && cut.MakeHit(plVec3::MakeZero(), vForward, 50.0f, 0.0f).m_bBreaksBone, "cuts: strong hits go through bone");
    Check(plMath::IsEqual(plMath::Abs(hit.m_vBlade.y), 1.0f, 0.001f), "cuts: a blade is level at zero degrees", hit.m_vBlade.y);

    cut.m_BladeAngle = plAngle::MakeFromDegree(90.0f);
    hit = cut.MakeHit(plVec3::MakeZero(), vForward, 10.0f, 0.0f);
    Check(plMath::IsEqual(plMath::Abs(hit.m_vBlade.z), 1.0f, 0.001f), "cuts: and upright at 90", hit.m_vBlade.z);

    hit = cut.MakeHit(plVec3::MakeZero(), plVec3(0, 0, -1), 10.0f, 0.0f);
    Check(hit.m_vBlade.IsNormalized(0.001f) && plMath::Abs(hit.m_vBlade.z) < 0.001f, "cuts: a blade from above lies across its way", hit.m_vBlade.z);

    cut.m_BladeAngle = plAngle();
    cut.m_BladeAngleVariance = plAngle::MakeFromDegree(30.0f);
    const float fTurned = cut.MakeHit(plVec3::MakeZero(), vForward, 10.0f, 1.0f).m_vBlade.z;
    Check(plMath::IsEqual(plMath::Abs(fTurned), 0.5f, 0.001f), "cuts: the angle varies", fTurned);

    cut.m_fAtDamage = 40.0f;
    Check(plMath::IsEqual(cut.MakeHit(plVec3::MakeZero(), vForward, 40.0f, 0.0f).m_fLength, 0.20f, 0.0001f), "cuts: full size at the given damage");
    Check(plMath::IsEqual(cut.MakeHit(plVec3::MakeZero(), vForward, 1.0f, 0.0f).m_fLength, 0.10f, 0.0001f), "cuts: not smaller than half");
    Check(plMath::IsEqual(cut.MakeHit(plVec3::MakeZero(), vForward, 9000.0f, 0.0f).m_fLength, 0.40f, 0.0001f), "cuts: not bigger than double");
  }

  /// A character with FPS health. The order of the components decides who gets a message first.
  struct Actor
  {
    Actor(plWorld& ref_world, bool bHealthFirst)
      : m_World(ref_world)
    {
      plGameObjectDesc desc;
      desc.m_bDynamic = true;
      ref_world.CreateObject(desc, m_pObject);
      desc.m_hParent = m_pObject->GetHandle();
      ref_world.CreateObject(desc, m_pBone);
      m_pBone->SetName("spine");

      if (bHealthFirst)
        plFpsHealthComponent::CreateComponent(m_pObject, m_pHealth);

      plFpsGoreComponent::CreateComponent(m_pObject, m_pBridge);
      m_pBridge->SetCuts(plResourceManager::LoadResource<plFpsGoreCutsResource>("Test.plFpsGoreCuts"));

      if (!bHealthFirst)
        plFpsHealthComponent::CreateComponent(m_pObject, m_pHealth);

      m_pHealth->m_fStartArmor = 0.0f;
      plTestWoundListComponent::CreateComponent(m_pObject, m_pList);
    }

    plUInt32 Shoot(float fDamage, plStringView sType, const plVec3& vPosition = plVec3(0.1f, 0.0f, 1.2f), bool bBypassArmor = false, float fDistance = 7.5f)
    {
      plMsgFpsDamage msg;
      msg.m_fDamage = fDamage;
      msg.m_sDamageType = sType;
      msg.m_sHitObjectName = m_pBone->GetName();
      msg.m_vGlobalPosition = vPosition;
      msg.m_vImpactDirection = plVec3(-3, 0, 0);
      msg.m_bBypassArmor = bBypassArmor;
      msg.m_fDistance = fDistance;

      const plUInt32 uiBefore = m_pList->m_Wounds.GetCount();
      m_pBone->SendEventMessage(msg, nullptr);
      return m_pList->m_Wounds.GetCount() - uiBefore;
    }

    plWorld& m_World;
    plGameObject* m_pObject = nullptr;
    plGameObject* m_pBone = nullptr;
    plFpsHealthComponent* m_pHealth = nullptr;
    plFpsGoreComponent* m_pBridge = nullptr;
    plTestWoundListComponent* m_pList = nullptr;
  };

  void StartWorld(plWorld& ref_world)
  {
    ref_world.GetClock().SetFixedTimeStep(plTime::MakeFromSeconds(1.0 / 60.0));
    ref_world.SetWorldSimulationEnabled(true);
    ref_world.GetOrCreateModule<plFpsWorldModule>();
  }

  void TestHits(bool bHealthFirst)
  {
    std::printf("--    %s\n", bHealthFirst ? "health gets messages first" : "gore gets messages first");

    plWorldDesc desc("FpsGoreHits");
    plWorld world(desc);
    PL_LOCK(world.GetWriteMarker());
    StartWorld(world);

    Actor actor(world, bHealthFirst);
    plGameObject* pShooter = nullptr;
    world.CreateObject(plGameObjectDesc(), pShooter);
    world.Update();

    plGoreComponent* pGore = nullptr;
    Check(actor.m_pObject->TryGetComponentOfBaseType(pGore), "hits: brings a gore component along");

    Check(actor.Shoot(40.0f, "Sword") == 1, "hits: a hit leaves one wound");
    if (!actor.m_pList->m_Wounds.IsEmpty())
    {
      const plMsgGoreHit& hit = actor.m_pList->m_Wounds[0];
      Check(hit.m_Kind == plGoreWoundKind::Blade && plMath::IsEqual(hit.m_fLength, 0.30f, 0.001f), "hits: in the size of its damage type", hit.m_fLength);
      Check(hit.m_vDirection.IsNormalized(0.001f) && hit.m_sHitObjectName == "spine", "hits: with direction and hitbox");
      Check(hit.m_fRange == 7.5f, "hits: and the way the shot went, for the mist", hit.m_fRange);
    }

    Check(actor.Shoot(20.0f, "Unknown") == 1 && actor.m_pList->m_Wounds.PeekBack().m_fLength == 0.0f, "hits: an unknown damage type makes a round wound");
    Check(actor.Shoot(5.0f, "Explosive", plVec3(0.1f, 0.0f, 1.1f), false, 0.0f) == 1 && actor.m_pList->m_Wounds.PeekBack().m_fRange < 0.0f, "hits: an explosion doesn't count as a shot from no distance");
    Check(actor.Shoot(5.0f, "", plVec3::MakeZero()) == 0, "hits: damage without a place leaves nothing");
    Check(actor.Shoot(5.0f, "", plVec3(0, 0, 1), true) == 0, "hits: drowning and falling leave nothing");

    // two pellets in one frame
    Check(actor.Shoot(2.0f, "Sword", plVec3(0.1f, 0, 1.0f)) + actor.Shoot(2.0f, "Sword", plVec3(0.1f, 0, 1.1f)) == 2, "hits: every pellet leaves its wound");

    // friendly fire
    plFpsWorldModule* pModule = world.GetOrCreateModule<plFpsWorldModule>();
    pModule->m_CanDamage = [](const plGameObject*, const plGameObject*)
    { return false; };

    plMsgFpsDamage friendly;
    friendly.m_fDamage = 10.0f;
    friendly.m_hInstigator = pShooter->GetHandle();
    friendly.m_vGlobalPosition = plVec3(0.1f, 0, 1.3f);
    friendly.m_vImpactDirection = plVec3(-1, 0, 0);
    const plUInt32 uiBefore = actor.m_pList->m_Wounds.GetCount();
    actor.m_pBone->SendEventMessage(friendly, nullptr);
    Check(actor.m_pList->m_Wounds.GetCount() == uiBefore, "hits: refused friendly fire leaves nothing");
    pModule->m_CanDamage.Invalidate();

    // plain damage goes the same way
    plMsgDamage plain;
    plain.m_fDamage = 5.0;
    plain.m_vGlobalPosition = plVec3(0.1f, 0, 1.25f);
    plain.m_vImpactDirection = plVec3(-1, 0, 0);
    actor.m_pBone->SendEventMessage(plain, nullptr);
    Check(actor.m_pList->m_Wounds.GetCount() == uiBefore + 1, "hits: plain damage leaves one wound, not two", actor.m_pList->m_Wounds.GetCount() - uiBefore);

    // the last hit, and hits on the body
    Check(actor.Shoot(500.0f, "Sword", plVec3(0.1f, 0, 1.35f)) == 1 && actor.m_pHealth->IsDead(), "hits: the hit that kills leaves its wound");
    Check(pGore != nullptr && pGore->IsDead(), "hits: gore knows about the death");
    world.Update();
    Check(actor.Shoot(20.0f, "Sword", plVec3(0.1f, 0, 1.15f)) == 1, "hits: hits on a body are passed on, the gore rules decide");

    actor.m_pHealth->Revive();
    Check(pGore != nullptr && !pGore->IsDead(), "hits: and about the revival");

    // the game goes online
    Check(pGore != nullptr && !pGore->IsShared(), "hits: alone, the player's Gore setting decides");
    pModule->m_AuthorityDelegate = []()
    { return true; };
    actor.Shoot(5.0f, "Sword", plVec3(0.1f, 0, 1.05f));
    Check(pGore != nullptr && pGore->IsShared(), "hits: in a network game it only decides what this player sees");
  }

  void TestWeapons()
  {
    plWorldDesc desc("FpsGoreWeapons");
    plWorld world(desc);
    PL_LOCK(world.GetWriteMarker());
    StartWorld(world);

    Actor actor(world, true);

    plFpsInventoryComponent* pInventory = nullptr;
    plFpsInventoryComponent::CreateComponent(actor.m_pObject, pInventory);
    plFpsWeaponComponent* pWeapon = nullptr;
    plFpsWeaponComponent::CreateComponent(actor.m_pBone, pWeapon);
    world.Update();

    for (const char* szWeapon : {"FpsGoreTest/Rifle", "FpsGoreTest/Shotgun", "FpsGoreTest/Pistol"})
      pInventory->GiveWeapon(szWeapon);

    plMsgGoreLimbLost lost;
    lost.m_sJoint = "calf_l";
    lost.m_Limb = plGoreLimbType::Leg;
    actor.m_pObject->SendMessage(lost);
    Check(pInventory->GetWeaponCount() == 3, "weapons: a lost leg changes nothing", pInventory->GetWeaponCount());

    lost.m_sJoint = "lowerarm_l";
    lost.m_Limb = plGoreLimbType::Arm;
    actor.m_pObject->SendMessage(lost);
    Check(pInventory->GetWeaponCount() == 2 && pWeapon->IsActive(), "weapons: without a hand to look at, the first lost arm drops the weapon in use", pInventory->GetWeaponCount());

    lost.m_sJoint = "upperarm_l";
    lost.m_bWasStump = true;
    actor.m_pObject->SendMessage(lost);
    Check(pInventory->GetWeaponCount() == 2 && pWeapon->IsActive(), "weapons: the rest of the same arm changes nothing", pInventory->GetWeaponCount());

    lost.m_sJoint = "lowerarm_r";
    lost.m_bWasStump = false;
    actor.m_pObject->SendMessage(lost);
    Check(!pWeapon->IsActive() && !pWeapon->GetWeaponData().IsValid(), "weapons: nobody shoots without arms");
    const plUInt32 uiLeft = pInventory->GetWeaponCount();
    Check(uiLeft == 1, "weapons: and that one is dropped too", uiLeft);

    actor.m_pHealth->Kill();
    actor.m_pHealth->Revive();
    Check(pWeapon->IsActive() && pWeapon->GetWeaponData().IsValid(), "weapons: a revived character has what is left in its inventory");

    // switched off
    actor.m_pBridge->m_bDropsWeapon = false;
    actor.m_pObject->SendMessage(lost);
    Check(pInventory->GetWeaponCount() == uiLeft && pWeapon->IsActive(), "weapons: Drops Weapon can be turned off");
  }

  /// A character that loses its arms, lives, and gets them back.
  void TestSurvivor()
  {
    plWorldDesc desc("FpsGoreSurvivor");
    plWorld world(desc);
    PL_LOCK(world.GetWriteMarker());
    StartWorld(world);

    Actor actor(world, true);

    plFpsWeaponComponent* pWeapon = nullptr;
    plFpsWeaponComponent::CreateComponent(actor.m_pBone, pWeapon);
    world.Update();

    const plFpsWeaponDataResourceHandle hRifle = plResourceManager::LoadResource<plFpsWeaponDataResource>("FpsGoreTest/Rifle");
    pWeapon->Equip(hRifle);

    auto LoseArms = [&]()
    {
      plMsgGoreLimbLost lost;
      lost.m_Limb = plGoreLimbType::Arm;
      for (const char* szJoint : {"lowerarm_l", "lowerarm_r"})
      {
        lost.m_sJoint = szJoint;
        actor.m_pObject->SendMessage(lost);
      }
    };

    LoseArms();
    Check(!pWeapon->IsActive() && !actor.m_pHealth->IsDead(), "survivor: unarmed, but alive");

    actor.m_pHealth->Revive();
    Check(pWeapon->IsActive() && pWeapon->GetWeaponData() == hRifle, "survivor: armed again when the next round starts");

    // on the machine of another player nobody is revived, only the limbs come back
    LoseArms();
    Check(!pWeapon->IsActive(), "survivor: unarmed once more");

    plMsgGoreLimbsRestored restored;
    actor.m_pObject->SendMessage(restored);
    Check(pWeapon->IsActive() && pWeapon->GetWeaponData() == hRifle, "survivor: armed as soon as the limbs are back");
  }
} // namespace

int main(int argc, const char** argv)
{
  PL_IGNORE_UNUSED(argc);
  PL_IGNORE_UNUSED(argv);

  plSetAssertHandler(PrintAssertAndExit);
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  plCrashHandler::SetCrashHandler(&plCrashHandler_WriteMiniDump::g_Instance);
  plStartup::StartupCoreSystems();

  TestCutSizes();

  Check(MountTempFolder().Succeeded(), "a folder for the test's files");
  {
    const plFpsGoreCutsResourceHandle hCuts = CreateCuts();
    Check(hCuts.IsValid(), "a cuts asset");

    TestHits(true);
    TestHits(false);
    TestWeapons();
    TestSurvivor();
  }

  std::printf("\n%u checks, %u failed\n", s_uiChecks, s_uiFailures);

  plResourceManager::FreeAllUnusedResources();
  plFileSystem::RemoveDataDirectoryGroup("FpsGoreTest");
  plStartup::ShutdownCoreSystems();
  return static_cast<int>(s_uiFailures);
}
