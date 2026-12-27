#pragma once

#include <FpsGorePlugin/FpsGoreCuts.h>

#include <Core/World/World.h>
#include <FpsPlugin/Weapons/FpsWeaponData.h>

class plFpsInventoryComponent;
class plFpsWeaponComponent;
class plGoreComponent;
struct plMsgDamage;
struct plMsgFpsDamage;
struct plMsgFpsDamaged;
struct plMsgFpsDied;
struct plMsgFpsRevived;

using plFpsGoreComponentManager = plComponentManager<class plFpsGoreComponent>;

/// \brief Connects the FPS health and weapons of a character to its gore.
///
/// Add it to the object with the plFpsHealthComponent. It brings a plGoreComponent for humans along when the object has none.
///
/// Only hits that the health takes leave wounds: none for friendly fire that is turned off, after a spawn, or when armour
/// stops everything. In a network game that makes the server decide, and plGoreComponent::GetState() carries the result.
class PL_FPSGOREPLUGIN_DLL plFpsGoreComponent : public plComponent
{
  PL_DECLARE_COMPONENT_TYPE(plFpsGoreComponent, plComponent, plFpsGoreComponentManager);

  //////////////////////////////////////////////////////////////////////////
  // plComponent

public:
  virtual void SerializeComponent(plWorldWriter& inout_stream) const override;
  virtual void DeserializeComponent(plWorldReader& inout_stream) override;

protected:
  virtual void OnSimulationStarted() override;

  //////////////////////////////////////////////////////////////////////////
  // plFpsGoreComponent

public:
  plFpsGoreComponent();
  ~plFpsGoreComponent();

  /// \brief The size of the wounds that each damage type makes.
  void SetCuts(const plFpsGoreCutsResourceHandle& hCuts) { m_hCuts = hCuts; } // [ property ]
  const plFpsGoreCutsResourceHandle& GetCuts() const { return m_hCuts; }      // [ property ]
  PL_ADD_RESOURCEHANDLE_ACCESSORS_WITH_SETTER(Cuts, m_hCuts, SetCuts);

  /// \brief The character drops its weapon with the arm that holds it, and is unarmed until it is revived.
  bool m_bDropsWeapon = true; // [ property ]

protected:
  void OnMsgDamage(plMsgDamage& ref_msg);                       // [ msg handler ]
  void OnMsgFpsDamage(plMsgFpsDamage& ref_msg);                 // [ msg handler ]
  void OnMsgFpsDamaged(plMsgFpsDamaged& ref_msg);               // [ msg handler ]
  void OnMsgFpsDied(plMsgFpsDied& ref_msg);                     // [ msg handler ]
  void OnMsgFpsRevived(plMsgFpsRevived& ref_msg);               // [ msg handler ]
  void OnMsgGoreLimbLost(plMsgGoreLimbLost& ref_msg);           // [ msg handler ]
  void OnMsgGoreLimbsRestored(plMsgGoreLimbsRestored& ref_msg); // [ msg handler ]

private:
  /// What a weapon sent.
  struct Attack
  {
    plVec3 m_vPosition = plVec3::MakeZero();
    plVec3 m_vDirection = plVec3::MakeZero();
    plString m_sDamageType;
    plString m_sHitObjectName;
    float m_fDamage = 0.0f;
    float m_fRange = -1.0f; ///< metres, below zero if the message doesn't tell
  };

  /// What the health made of it.
  struct Result
  {
    plVec3 m_vPosition = plVec3::MakeZero();
    float m_fDamage = 0.0f;
  };

  void OnAttack(const Attack& attack);
  void Wound(const Attack& attack, float fDamage);

  /// In a network game, the Gore setting of the player at the server must not decide for everybody.
  void ShareGore(plGoreComponent& ref_gore);

  plGoreComponent* GetGore();
  plFpsWeaponComponent* GetWeapon();
  plFpsInventoryComponent* GetInventory();
  void DropWeapon();
  void Disarm();

  /// The arms are back, and with them the weapon.
  void Rearm();

  plFpsGoreCutsResourceHandle m_hCuts;
  plComponentHandle m_hGore;
  plComponentHandle m_hWeapon;

  // The health and this component get the same message, in either order. Whichever comes first waits here for the other,
  // within one frame.
  Attack m_Attack;
  Result m_Result;
  plTime m_AttackTime = plTime::MakeFromSeconds(-1);
  plTime m_ResultTime = plTime::MakeFromSeconds(-1);

  plUInt32 m_uiLostArms = 0;
  plFpsWeaponDataResourceHandle m_hOldWeapon;
  bool m_bUnarmed = false;
};
