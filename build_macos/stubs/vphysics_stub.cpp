// Minimal 64-bit ARM64 VPhysics stub for Portal 2 macOS bringup.
#include "vphysics_interface.h"
#include "vphysics/performance.h"
#include "vphysics/stats.h"
#include "vphysics/object_hash.h"
#include "vphysics/collision_set.h"
#include "vphysics/player_controller.h"
#include "vphysics/friction.h"
#include "vcollide_parse.h"
#include "tier1/tier1.h"
#include "tier1/interface.h"
#include "appframework/iappsystem.h"
#include "cmodel.h"
#include "mathlib/mathlib.h"
#include <string.h>

static inline void ClearTraceNoHit( trace_t *ptr )
{
	if ( !ptr ) return;
	memset( ptr, 0, sizeof(*ptr) );
	ptr->fraction = 1.0f;
	ptr->fractionleftsolid = 0.0f;
	ptr->startsolid = false;
	ptr->allsolid = false;
}

static inline void ClearTraceNoHitRay( const Ray_t &ray, trace_t *ptr )
{
	if ( !ptr ) return;
	ClearTraceNoHit( ptr );
	ptr->startpos = ray.m_Start + ray.m_StartOffset;
	ptr->endpos = ptr->startpos + ray.m_Delta;
}

class CPhysicsFrictionSnapshotStub : public IPhysicsFrictionSnapshot
{
public:
	virtual bool IsValid() { return false; }
	virtual IPhysicsObject *GetObject( int ) { return NULL; }
	virtual int GetMaterial( int ) { return 0; }
	virtual void GetContactPoint( Vector &out ) { out.Init(); }
	virtual void GetSurfaceNormal( Vector &out ) { out.Init(0, 0, 1); }
	virtual float GetNormalForce() { return 0.0f; }
	virtual float GetEnergyAbsorbed() { return 0.0f; }
	virtual void RecomputeFriction() {}
	virtual void ClearFrictionForce() {}
	virtual void MarkContactForDelete() {}
	virtual void DeleteAllMarkedContacts( bool ) {}
	virtual void NextFrictionData() {}
	virtual float GetFrictionCoefficient() { return 0.0f; }
};

class CPhysicsShadowControllerStub : public IPhysicsShadowController
{
	IPhysicsObject *m_pObj;
	Vector m_targetPos;
	QAngle m_targetAng;
	float m_maxSpeed;
	float m_maxAngSpeed;
	float m_teleportDist;
	float m_lastTimeOffset;
	bool m_bAllowTrans;
	bool m_bAllowRot;
	bool m_bPhysControlled;
public:
	CPhysicsShadowControllerStub( IPhysicsObject *pObj, bool allowTrans, bool allowRot )
		: m_pObj(pObj), m_targetPos(0,0,0), m_targetAng(0,0,0),
		  m_maxSpeed(1000.0f), m_maxAngSpeed(1000.0f), m_teleportDist(0.0f), m_lastTimeOffset(0.0f),
		  m_bAllowTrans(allowTrans), m_bAllowRot(allowRot), m_bPhysControlled(false) {}

	virtual void Update( const Vector &pos, const QAngle &ang, float timeOffset ) {
		m_targetPos = pos; m_targetAng = ang; m_lastTimeOffset = timeOffset;
		if (m_pObj) m_pObj->SetPosition(pos, ang, true);
	}
	virtual void MaxSpeed( float ms, float mas ) { m_maxSpeed = ms; m_maxAngSpeed = mas; }
	virtual void StepUp( float ) {}
	virtual void SetTeleportDistance( float d ) { m_teleportDist = d; }
	virtual bool AllowsTranslation() { return m_bAllowTrans; }
	virtual bool AllowsRotation() { return m_bAllowRot; }
	virtual void SetPhysicallyControlled( bool b ) { m_bPhysControlled = b; }
	virtual bool IsPhysicallyControlled() { return m_bPhysControlled; }
	virtual void GetLastImpulse( Vector *pOut ) { if (pOut) pOut->Init(); }
	virtual void UseShadowMaterial( bool ) {}
	virtual void ObjectMaterialChanged( int ) {}
	virtual float GetTargetPosition( Vector *pPos, QAngle *pAng ) {
		if (pPos) *pPos = m_targetPos;
		if (pAng) *pAng = m_targetAng;
		return m_lastTimeOffset;
	}
	virtual float GetTeleportDistance( void ) { return m_teleportDist; }
	virtual void GetMaxSpeed( float *pms, float *pmas ) {
		if (pms) *pms = m_maxSpeed;
		if (pmas) *pmas = m_maxAngSpeed;
	}
};

class CPhysicsObjectStub : public IPhysicsObject
{
	Vector m_pos;
	QAngle m_ang;
	Vector m_vel;
	AngularImpulse m_angVel;
	void *m_pGameData;
	const CPhysCollide *m_pCollide;
	CPhysicsShadowControllerStub *m_pShadow;
	float m_mass;
	float m_radius;
	int m_matIndex;
	unsigned int m_contents;
	unsigned short m_gameFlags;
	unsigned short m_gameIndex;
	unsigned short m_cbFlags;
	uint32 m_collHints;
	bool m_bStatic;
	bool m_bAsleep;
	bool m_bTrigger;
	bool m_bCollision;
	bool m_bGravity;
	bool m_bDrag;
	bool m_bMotion;
public:
	CPhysicsObjectStub( const CPhysCollide *pCol, int matIdx, const Vector &pos, const QAngle &ang, bool isStatic )
		: m_pos(pos), m_ang(ang), m_vel(0,0,0), m_angVel(0,0,0), m_pGameData(NULL), m_pCollide(pCol),
		  m_pShadow(NULL), m_mass(1.0f), m_radius(16.0f), m_matIndex(matIdx), m_contents(0),
		  m_gameFlags(0), m_gameIndex(0), m_cbFlags(0), m_collHints(0),
		  m_bStatic(isStatic), m_bAsleep(true), m_bTrigger(false),
		  m_bCollision(true), m_bGravity(!isStatic), m_bDrag(false), m_bMotion(!isStatic) {}
	virtual ~CPhysicsObjectStub() { delete m_pShadow; }

	virtual bool IsStatic() const { return m_bStatic; }
	virtual bool IsAsleep() const { return m_bAsleep; }
	virtual bool IsTrigger() const { return m_bTrigger; }
	virtual bool IsFluid() const { return false; }
	virtual bool IsHinged() const { return false; }
	virtual bool IsCollisionEnabled() const { return m_bCollision; }
	virtual bool IsGravityEnabled() const { return m_bGravity; }
	virtual bool IsDragEnabled() const { return m_bDrag; }
	virtual bool IsMotionEnabled() const { return m_bMotion; }
	virtual bool IsMoveable() const { return m_bMotion && !m_bStatic; }
	virtual bool IsAttachedToConstraint(bool) const { return false; }
	virtual void EnableCollisions( bool e ) { m_bCollision = e; }
	virtual void EnableGravity( bool e ) { m_bGravity = e; }
	virtual void EnableDrag( bool e ) { m_bDrag = e; }
	virtual void EnableMotion( bool e ) { m_bMotion = e; }
	virtual void SetGameData( void *p ) { m_pGameData = p; }
	virtual void *GetGameData( void ) const { return m_pGameData; }
	virtual void SetGameFlags( unsigned short f ) { m_gameFlags = f; }
	virtual unsigned short GetGameFlags( void ) const { return m_gameFlags; }
	virtual void SetGameIndex( unsigned short i ) { m_gameIndex = i; }
	virtual unsigned short GetGameIndex( void ) const { return m_gameIndex; }
	virtual void SetCallbackFlags( unsigned short f ) { m_cbFlags = f; }
	virtual unsigned short GetCallbackFlags( void ) const { return m_cbFlags; }
	virtual void Wake( void ) { m_bAsleep = false; }
	virtual void Sleep( void ) { m_bAsleep = true; }
	virtual void RecheckCollisionFilter() {}
	virtual void RecheckContactPoints( bool ) {}
	virtual void SetMass( float m ) { m_mass = m > 0 ? m : 1.0f; }
	virtual float GetMass( void ) const { return m_mass; }
	virtual float GetInvMass( void ) const { return 1.0f / m_mass; }
	virtual Vector GetInertia( void ) const { return Vector(1,1,1); }
	virtual Vector GetInvInertia( void ) const { return Vector(1,1,1); }
	virtual void SetInertia( const Vector & ) {}
	virtual void SetDamping( const float *, const float * ) {}
	virtual void GetDamping( float *s, float *r ) const { if (s) *s = 0; if (r) *r = 0; }
	virtual void SetDragCoefficient( float *, float * ) {}
	virtual void SetBuoyancyRatio( float ) {}
	virtual int GetMaterialIndex() const { return m_matIndex; }
	virtual void SetMaterialIndex( int m ) { m_matIndex = m; }
	virtual unsigned int GetContents() const { return m_contents; }
	virtual void SetContents( unsigned int c ) { m_contents = c; }
	virtual float GetSphereRadius() const { return m_radius; }
	virtual void SetSphereRadius( float r ) { m_radius = r; }
	virtual float GetEnergy() const { return 0.0f; }
	virtual Vector GetMassCenterLocalSpace() const { return Vector(0,0,0); }
	virtual void SetPosition( const Vector &p, const QAngle &a, bool ) { m_pos = p; m_ang = a; }
	virtual void SetPositionMatrix( const matrix3x4_t &m, bool ) { MatrixAngles( m, m_ang, m_pos ); }
	virtual void GetPosition( Vector *p, QAngle *a ) const { if (p) *p = m_pos; if (a) *a = m_ang; }
	virtual void GetPositionMatrix( matrix3x4_t *m ) const { if (m) AngleMatrix( m_ang, m_pos, *m ); }
	virtual void SetVelocity( const Vector *v, const AngularImpulse *av ) { if (v) m_vel = *v; if (av) m_angVel = *av; }
	virtual void SetVelocityInstantaneous( const Vector *v, const AngularImpulse *av ) { SetVelocity(v, av); }
	virtual void GetVelocity( Vector *v, AngularImpulse *av ) const { if (v) *v = m_vel; if (av) *av = m_angVel; }
	virtual void AddVelocity( const Vector *v, const AngularImpulse *av ) { if (v) m_vel += *v; if (av) m_angVel += *av; }
	virtual void GetVelocityAtPoint( const Vector &, Vector *v ) const { if (v) *v = m_vel; }
	virtual void GetImplicitVelocity( Vector *v, AngularImpulse *av ) const { GetVelocity(v, av); }
	virtual void LocalToWorld( Vector *w, const Vector &l ) const { if (w) *w = m_pos + l; }
	virtual void WorldToLocal( Vector *l, const Vector &w ) const { if (l) *l = w - m_pos; }
	virtual void LocalToWorldVector( Vector *w, const Vector &l ) const { if (w) *w = l; }
	virtual void WorldToLocalVector( Vector *l, const Vector &w ) const { if (l) *l = w; }
	virtual void ApplyForceCenter( const Vector & ) {}
	virtual void ApplyForceOffset( const Vector &, const Vector & ) {}
	virtual void ApplyTorqueCenter( const AngularImpulse & ) {}
	virtual void CalculateForceOffset( const Vector &, const Vector &, Vector *cf, AngularImpulse *ct ) const { if (cf) cf->Init(); if (ct) ct->Init(); }
	virtual void CalculateVelocityOffset( const Vector &, const Vector &, Vector *cv, AngularImpulse *cav ) const { if (cv) cv->Init(); if (cav) cav->Init(); }
	virtual float CalculateLinearDrag( const Vector & ) const { return 0.0f; }
	virtual float CalculateAngularDrag( const Vector & ) const { return 0.0f; }
	virtual bool GetContactPoint( Vector *, IPhysicsObject ** ) const { return false; }
	virtual void SetShadow( float ms, float mas, bool allowTrans, bool allowRot ) {
		if (!m_pShadow) m_pShadow = new CPhysicsShadowControllerStub(this, allowTrans, allowRot);
		m_pShadow->MaxSpeed(ms, mas);
	}
	virtual void UpdateShadow( const Vector &p, const QAngle &a, bool, float dt ) {
		m_pos = p; m_ang = a;
		if (m_pShadow) m_pShadow->Update(p, a, dt);
	}
	virtual int GetShadowPosition( Vector *p, QAngle *a ) const { if (p) *p = m_pos; if (a) *a = m_ang; return 0; }
	virtual IPhysicsShadowController *GetShadowController( void ) const {
		if (!m_pShadow) const_cast<CPhysicsObjectStub*>(this)->m_pShadow = new CPhysicsShadowControllerStub(const_cast<CPhysicsObjectStub*>(this), true, true);
		return m_pShadow;
	}
	virtual void RemoveShadowController() { delete m_pShadow; m_pShadow = NULL; }
	virtual float ComputeShadowControl( const hlshadowcontrol_params_t &, float, float ) { return 0.0f; }
	virtual const CPhysCollide *GetCollide( void ) const { return m_pCollide; }
	virtual const char *GetName() const { return "stub_phys"; }
	virtual void BecomeTrigger() { m_bTrigger = true; }
	virtual void RemoveTrigger() { m_bTrigger = false; }
	virtual void BecomeHinged( int ) {}
	virtual void RemoveHinged() {}
	virtual IPhysicsFrictionSnapshot *CreateFrictionSnapshot() { return new CPhysicsFrictionSnapshotStub(); }
	virtual void DestroyFrictionSnapshot( IPhysicsFrictionSnapshot *p ) { delete p; }
	virtual void OutputDebugInfo() const {}
	virtual void WeldToObject( IPhysicsObject * ) {}
	virtual void RemoveWeld( IPhysicsObject * ) {}
	virtual void RemoveAllWelds( void ) {}
	virtual void SetUseAlternateGravity( bool ) {}
	virtual void SetCollisionHints( uint32 h ) { m_collHints = h; }
	virtual uint32 GetCollisionHints() const { return m_collHints; }
	virtual IPredictedPhysicsObject *GetPredictedInterface( void ) const { return NULL; }
	virtual void SyncWith( IPhysicsObject * ) {}
};

class CVPhysicsKeyParserStub : public IVPhysicsKeyParser
{
	bool m_bDone;
public:
	CVPhysicsKeyParserStub() : m_bDone(false) {}
	virtual const char *GetCurrentBlockName( void ) { return m_bDone ? "" : "solid"; }
	virtual bool Finished( void ) { return m_bDone; }
	virtual void ParseSolid( solid_t *pSolid, IVPhysicsKeyHandler * ) {
		m_bDone = true;
		if ( pSolid ) {
			memset( pSolid, 0, sizeof(*pSolid) );
			pSolid->index = 0;
			pSolid->params.mass = 1.0f;
			pSolid->params.inertia = 1.0f;
			pSolid->params.enableCollisions = true;
			strncpy( pSolid->surfaceprop, "default", sizeof(pSolid->surfaceprop) - 1 );
		}
	}
	virtual void ParseFluid( fluid_t *, IVPhysicsKeyHandler * ) { m_bDone = true; }
	virtual void ParseRagdollConstraint( constraint_ragdollparams_t *, IVPhysicsKeyHandler * ) { m_bDone = true; }
	virtual void ParseSurfaceTable( int *, IVPhysicsKeyHandler * ) { m_bDone = true; }
	virtual void ParseCustom( void *, IVPhysicsKeyHandler * ) { m_bDone = true; }
	virtual void ParseVehicle( vehicleparams_t *, IVPhysicsKeyHandler * ) { m_bDone = true; }
	virtual void SkipBlock( void ) { m_bDone = true; }
	virtual void ParseCollisionRules( ragdollcollisionrules_t *, IVPhysicsKeyHandler * ) { m_bDone = true; }
	virtual void ParseRagdollAnimatedFriction( ragdollanimatedfriction_t *, IVPhysicsKeyHandler * ) { m_bDone = true; }
};

class CPhysicsObjectPairHashStub : public IPhysicsObjectPairHash
{
public:
	virtual void AddObjectPair( void *, void * ) {}
	virtual void RemoveObjectPair( void *, void * ) {}
	virtual bool IsObjectPairInHash( void *, void * ) { return false; }
	virtual void RemoveAllPairsForObject( void * ) {}
	virtual bool IsObjectInHash( void * ) { return false; }
	virtual int GetPairCountForObject( void * ) { return 0; }
	virtual int GetPairListForObject( void *, int, void ** ) { return 0; }
};

class CPhysicsCollisionSetStub : public IPhysicsCollisionSet
{
public:
	virtual void EnableCollisions( int, int ) {}
	virtual void DisableCollisions( int, int ) {}
	virtual bool ShouldCollide( int, int ) { return true; }
};

class CPhysicsPlayerControllerStub : public IPhysicsPlayerController
{
	IPhysicsObject *m_pObj;
	Vector m_pos;
	Vector m_vel;
public:
	CPhysicsPlayerControllerStub( IPhysicsObject *pObj ) : m_pObj(pObj), m_pos(0,0,0), m_vel(0,0,0) {}
	virtual void Update( const Vector &p, const Vector &v, float, bool, IPhysicsObject * ) { m_pos = p; m_vel = v; if (m_pObj) m_pObj->SetPosition(p, vec3_angle, true); }
	virtual void SetEventHandler( IPhysicsPlayerControllerEvent * ) {}
	virtual bool IsInContact( void ) { return true; }
	virtual void MaxSpeed( const Vector & ) {}
	virtual void SetObject( IPhysicsObject *p ) { m_pObj = p; }
	virtual int GetShadowPosition( Vector *p, QAngle *a ) { if (p) *p = m_pos; if (a) a->Init(); return 0; }
	virtual void StepUp( float ) {}
	virtual void Jump() {}
	virtual void GetShadowVelocity( Vector *v ) { if (v) *v = m_vel; }
	virtual IPhysicsObject *GetObject() { return m_pObj; }
	virtual void GetLastImpulse( Vector *p ) { if (p) p->Init(); }
	virtual void SetPushMassLimit( float ) {}
	virtual void SetPushSpeedLimit( float ) {}
	virtual float GetPushMassLimit() { return 1000.0f; }
	virtual float GetPushSpeedLimit() { return 1000.0f; }
	virtual bool WasFrozen() { return false; }
	virtual uint32 GetContactState( uint16 ) { return 0; }
};

class CPhysicsEnvironmentStub : public IPhysicsEnvironment
{
	Vector m_gravity;
	Vector m_altGravity;
	float m_airDensity;
	float m_timestep;
	float m_simTime;
	physics_performanceparams_t m_perf;
	bool m_bPredicted;
	int m_predCmd;
public:
	CPhysicsEnvironmentStub()
		: m_gravity(0, 0, -600.0f), m_altGravity(0, 0, -600.0f),
		  m_airDensity(2.0f), m_timestep(1.0f / 60.0f), m_simTime(0.0f),
		  m_bPredicted(false), m_predCmd(0)
	{
		m_perf.Defaults();
	}

	virtual void SetDebugOverlay( CreateInterfaceFn ) {}
	virtual IVPhysicsDebugOverlay *GetDebugOverlay( void ) { return NULL; }
	virtual void SetGravity( const Vector &g ) { m_gravity = g; }
	virtual void GetGravity( Vector *g ) const { if (g) *g = m_gravity; }
	virtual void SetAirDensity( float d ) { m_airDensity = d; }
	virtual float GetAirDensity( void ) const { return m_airDensity; }
	virtual IPhysicsObject *CreatePolyObject( const CPhysCollide *c, int m, const Vector &p, const QAngle &a, objectparams_t *params ) {
		CPhysicsObjectStub *o = new CPhysicsObjectStub(c, m, p, a, false);
		if (params) { o->SetGameData(params->pGameData); o->SetMass(params->mass); }
		return o;
	}
	virtual IPhysicsObject *CreatePolyObjectStatic( const CPhysCollide *c, int m, const Vector &p, const QAngle &a, objectparams_t *params ) {
		CPhysicsObjectStub *o = new CPhysicsObjectStub(c, m, p, a, true);
		if (params) { o->SetGameData(params->pGameData); }
		return o;
	}
	virtual IPhysicsObject *CreateSphereObject( float r, int m, const Vector &p, const QAngle &a, objectparams_t *params, bool isStatic ) {
		CPhysicsObjectStub *o = new CPhysicsObjectStub(NULL, m, p, a, isStatic);
		o->SetSphereRadius(r);
		if (params) { o->SetGameData(params->pGameData); o->SetMass(params->mass); }
		return o;
	}
	virtual void DestroyObject( IPhysicsObject *p ) { delete p; }
	virtual IPhysicsFluidController *CreateFluidController( IPhysicsObject *, fluidparams_t * ) { return NULL; }
	virtual void DestroyFluidController( IPhysicsFluidController * ) {}
	virtual IPhysicsSpring *CreateSpring( IPhysicsObject *, IPhysicsObject *, springparams_t * ) { return NULL; }
	virtual void DestroySpring( IPhysicsSpring * ) {}
	virtual IPhysicsConstraint *CreateRagdollConstraint( IPhysicsObject *, IPhysicsObject *, IPhysicsConstraintGroup *, const constraint_ragdollparams_t & ) { return NULL; }
	virtual IPhysicsConstraint *CreateHingeConstraint( IPhysicsObject *, IPhysicsObject *, IPhysicsConstraintGroup *, const constraint_hingeparams_t & ) { return NULL; }
	virtual IPhysicsConstraint *CreateFixedConstraint( IPhysicsObject *, IPhysicsObject *, IPhysicsConstraintGroup *, const constraint_fixedparams_t & ) { return NULL; }
	virtual IPhysicsConstraint *CreateSlidingConstraint( IPhysicsObject *, IPhysicsObject *, IPhysicsConstraintGroup *, const constraint_slidingparams_t & ) { return NULL; }
	virtual IPhysicsConstraint *CreateBallsocketConstraint( IPhysicsObject *, IPhysicsObject *, IPhysicsConstraintGroup *, const constraint_ballsocketparams_t & ) { return NULL; }
	virtual IPhysicsConstraint *CreatePulleyConstraint( IPhysicsObject *, IPhysicsObject *, IPhysicsConstraintGroup *, const constraint_pulleyparams_t & ) { return NULL; }
	virtual IPhysicsConstraint *CreateLengthConstraint( IPhysicsObject *, IPhysicsObject *, IPhysicsConstraintGroup *, const constraint_lengthparams_t & ) { return NULL; }
	virtual void DestroyConstraint( IPhysicsConstraint * ) {}
	virtual IPhysicsConstraintGroup *CreateConstraintGroup( const constraint_groupparams_t & ) { return NULL; }
	virtual void DestroyConstraintGroup( IPhysicsConstraintGroup * ) {}
	virtual IPhysicsShadowController *CreateShadowController( IPhysicsObject *pObj, bool allowTrans, bool allowRot ) { return new CPhysicsShadowControllerStub(pObj, allowTrans, allowRot); }
	virtual void DestroyShadowController( IPhysicsShadowController *p ) { delete p; }
	virtual IPhysicsPlayerController *CreatePlayerController( IPhysicsObject *pObj ) { return new CPhysicsPlayerControllerStub(pObj); }
	virtual void DestroyPlayerController( IPhysicsPlayerController *p ) { delete p; }
	virtual IPhysicsMotionController *CreateMotionController( IMotionEvent * ) { return NULL; }
	virtual void DestroyMotionController( IPhysicsMotionController * ) {}
	virtual IPhysicsVehicleController *CreateVehicleController( IPhysicsObject *, const vehicleparams_t &, unsigned int, IPhysicsGameTrace * ) { return NULL; }
	virtual void DestroyVehicleController( IPhysicsVehicleController * ) {}
	virtual void SetCollisionSolver( IPhysicsCollisionSolver * ) {}
	virtual void Simulate( float dt ) { m_simTime += dt; }
	virtual bool IsInSimulation() const { return false; }
	virtual float GetSimulationTimestep() const { return m_timestep; }
	virtual void SetSimulationTimestep( float t ) { m_timestep = t; }
	virtual float GetSimulationTime() const { return m_simTime; }
	virtual void ResetSimulationClock() { m_simTime = 0.0f; }
	virtual float GetNextFrameTime( void ) const { return m_simTime + m_timestep; }
	virtual void SetCollisionEventHandler( IPhysicsCollisionEvent * ) {}
	virtual void SetObjectEventHandler( IPhysicsObjectEvent * ) {}
	virtual void SetConstraintEventHandler( IPhysicsConstraintEvent * ) {}
	virtual void SetQuickDelete( bool ) {}
	virtual int GetActiveObjectCount() const { return 0; }
	virtual void GetActiveObjects( IPhysicsObject ** ) const {}
	virtual const IPhysicsObject **GetObjectList( int *pCount ) const { if (pCount) *pCount = 0; return NULL; }
	virtual bool TransferObject( IPhysicsObject *, IPhysicsEnvironment * ) { return false; }
	virtual void CleanupDeleteList( void ) {}
	virtual void EnableDeleteQueue( bool ) {}
	virtual bool Save( const physsaveparams_t & ) { return true; }
	virtual void PreRestore( const physprerestoreparams_t & ) {}
	virtual bool Restore( const physrestoreparams_t & ) { return true; }
	virtual void PostRestore() {}
	virtual bool IsCollisionModelUsed( CPhysCollide * ) const { return false; }
	virtual void TraceRay( const Ray_t &ray, unsigned int, IPhysicsTraceFilter *, trace_t *pTrace ) { ClearTraceNoHitRay(ray, pTrace); }
	virtual void SweepCollideable( const CPhysCollide *, const Vector &start, const Vector &end, const QAngle &, unsigned int, IPhysicsTraceFilter *, trace_t *pTrace ) {
		ClearTraceNoHit(pTrace);
		if (pTrace) { pTrace->startpos = start; pTrace->endpos = end; }
	}
	virtual void GetPerformanceSettings( physics_performanceparams_t *pOut ) const { if (pOut) *pOut = m_perf; }
	virtual void SetPerformanceSettings( const physics_performanceparams_t *pSet ) { if (pSet) m_perf = *pSet; }
	virtual void ReadStats( physics_stats_t *pOut ) { if (pOut) memset(pOut, 0, sizeof(*pOut)); }
	virtual void ClearStats() {}
	virtual unsigned int GetObjectSerializeSize( IPhysicsObject * ) const { return 0; }
	virtual void SerializeObjectToBuffer( IPhysicsObject *, unsigned char *, unsigned int ) {}
	virtual IPhysicsObject *UnserializeObjectFromBuffer( void *, unsigned char *, unsigned int, bool ) { return NULL; }
	virtual void EnableConstraintNotify( bool ) {}
	virtual void DebugCheckContacts( void ) {}
	virtual void SetAlternateGravity( const Vector &g ) { m_altGravity = g; }
	virtual void GetAlternateGravity( Vector *g ) const { if (g) *g = m_altGravity; }
	virtual float GetDeltaFrameTime( int ) const { return m_timestep; }
	virtual void ForceObjectsToSleep( IPhysicsObject **, int ) {}
	virtual void SetPredicted( bool p ) { m_bPredicted = p; }
	virtual bool IsPredicted( void ) { return m_bPredicted; }
	virtual void SetPredictionCommandNum( int c ) { m_predCmd = c; }
	virtual int GetPredictionCommandNum( void ) { return m_predCmd; }
	virtual void DoneReferencingPreviousCommands( int ) {}
	virtual void RestorePredictedSimulation( void ) {}
	virtual void DestroyCollideOnDeadObjectFlush( CPhysCollide * ) {}
};

class CPhysicsCollisionStub;
class CPhysicsSurfacePropsStub;
extern CPhysicsCollisionStub g_PhysicsCollision;
extern CPhysicsSurfacePropsStub g_PhysicsSurfaceProps;

class CPhysicsStub : public CTier1AppSystem<IPhysics>
{
public:
	virtual void *QueryInterface( const char *pInterfaceName ) {
		if ( !strcmp( pInterfaceName, VPHYSICS_INTERFACE_VERSION ) ) return (IPhysics *)this;
		if ( !strcmp( pInterfaceName, VPHYSICS_COLLISION_INTERFACE_VERSION ) ) return (IPhysicsCollision *)&g_PhysicsCollision;
		if ( !strcmp( pInterfaceName, VPHYSICS_SURFACEPROPS_INTERFACE_VERSION ) ) return (IPhysicsSurfaceProps *)&g_PhysicsSurfaceProps;
		return NULL;
	}
	virtual IPhysicsEnvironment *CreateEnvironment( void ) { return new CPhysicsEnvironmentStub(); }
	virtual void DestroyEnvironment( IPhysicsEnvironment *p ) { delete p; }
	virtual IPhysicsEnvironment *GetActiveEnvironmentByIndex( int ) { return NULL; }
	virtual IPhysicsObjectPairHash *CreateObjectPairHash() { return new CPhysicsObjectPairHashStub(); }
	virtual void DestroyObjectPairHash( IPhysicsObjectPairHash *p ) { delete p; }
	virtual IPhysicsCollisionSet *FindOrCreateCollisionSet( unsigned int, int ) { static CPhysicsCollisionSetStub s; return &s; }
	virtual IPhysicsCollisionSet *FindCollisionSet( unsigned int ) { static CPhysicsCollisionSetStub s; return &s; }
	virtual void DestroyAllCollisionSets() {}
};

class CPhysicsCollisionStub : public IPhysicsCollision
{
public:
	virtual CPhysConvex *ConvexFromVerts( Vector **, int ) { return (CPhysConvex *)0x1; }
	virtual CPhysConvex *ConvexFromPlanes( float *, int, float ) { return (CPhysConvex *)0x1; }
	virtual float ConvexVolume( CPhysConvex * ) { return 1.0f; }
	virtual float ConvexSurfaceArea( CPhysConvex * ) { return 1.0f; }
	virtual void SetConvexGameData( CPhysConvex *, unsigned int ) {}
	virtual void ConvexFree( CPhysConvex * ) {}
	virtual CPhysConvex *BBoxToConvex( const Vector &, const Vector & ) { return (CPhysConvex *)0x1; }
	virtual CPhysConvex *ConvexFromConvexPolyhedron( const CPolyhedron & ) { return (CPhysConvex *)0x1; }
	virtual void ConvexesFromConvexPolygon( const Vector &, const Vector *, int, CPhysConvex ** ) {}
	virtual CPhysPolysoup *PolysoupCreate( void ) { return (CPhysPolysoup *)0x1; }
	virtual void PolysoupDestroy( CPhysPolysoup * ) {}
	virtual void PolysoupAddTriangle( CPhysPolysoup *, const Vector &, const Vector &, const Vector &, int ) {}
	virtual CPhysCollide *ConvertPolysoupToCollide( CPhysPolysoup *, bool ) { return (CPhysCollide *)0x1; }
	virtual CPhysCollide *ConvertConvexToCollide( CPhysConvex **, int ) { return (CPhysCollide *)0x1; }
	virtual CPhysCollide *ConvertConvexToCollideParams( CPhysConvex **, int, const convertconvexparams_t & ) { return (CPhysCollide *)0x1; }
	virtual void DestroyCollide( CPhysCollide * ) {}
	virtual int CollideSize( CPhysCollide * ) { return 0; }
	virtual int CollideWrite( char *, CPhysCollide *, bool ) { return 0; }
	virtual CPhysCollide *UnserializeCollide( char *, int, int ) { return (CPhysCollide *)0x1; }
	virtual float CollideVolume( CPhysCollide * ) { return 1.0f; }
	virtual float CollideSurfaceArea( CPhysCollide * ) { return 1.0f; }
	virtual Vector CollideGetExtent( const CPhysCollide *, const Vector &origin, const QAngle &, const Vector & ) { return origin; }
	virtual void CollideGetAABB( Vector *pMins, Vector *pMaxs, const CPhysCollide *, const Vector &origin, const QAngle & ) {
		if (pMins) *pMins = origin;
		if (pMaxs) *pMaxs = origin;
	}
	virtual void CollideGetMassCenter( CPhysCollide *, Vector *pOut ) { if (pOut) pOut->Init(); }
	virtual void CollideSetMassCenter( CPhysCollide *, const Vector & ) {}
	virtual Vector CollideGetOrthographicAreas( const CPhysCollide * ) { return Vector(1,1,1); }
	virtual void CollideSetOrthographicAreas( CPhysCollide *, const Vector & ) {}
	virtual int CollideIndex( const CPhysCollide * ) { return 0; }
	virtual CPhysCollide *BBoxToCollide( const Vector &, const Vector & ) { return (CPhysCollide *)0x1; }
	virtual int GetConvexesUsedInCollideable( const CPhysCollide *, CPhysConvex **, int ) { return 0; }
	virtual void TraceBox( const Vector &start, const Vector &end, const Vector &, const Vector &, const CPhysCollide *, const Vector &, const QAngle &, trace_t *ptr ) {
		ClearTraceNoHit(ptr);
		if (ptr) { ptr->startpos = start; ptr->endpos = end; }
	}
	virtual void TraceBox( const Ray_t &ray, const CPhysCollide *, const Vector &, const QAngle &, trace_t *ptr ) { ClearTraceNoHitRay(ray, ptr); }
	virtual void TraceBox( const Ray_t &ray, unsigned int, IConvexInfo *, const CPhysCollide *, const Vector &, const QAngle &, trace_t *ptr ) { ClearTraceNoHitRay(ray, ptr); }
	virtual void TraceCollide( const Vector &start, const Vector &end, const CPhysCollide *, const QAngle &, const CPhysCollide *, const Vector &, const QAngle &, trace_t *ptr ) {
		ClearTraceNoHit(ptr);
		if (ptr) { ptr->startpos = start; ptr->endpos = end; }
	}
	virtual bool IsBoxIntersectingCone( const Vector &, const Vector &, const truncatedcone_t & ) { return false; }
	virtual void VCollideLoad( vcollide_t *pOut, int solidCount, const char *, int, bool ) {
		if (pOut) {
			memset(pOut, 0, sizeof(*pOut));
			int n = solidCount > 0 ? solidCount : 1;
			pOut->solidCount = n;
			pOut->solids = new CPhysCollide*[n];
			for (int i = 0; i < n; ++i) pOut->solids[i] = (CPhysCollide *)(uintptr_t)(i + 1);
			pOut->pKeyValues = new char[1];
			pOut->pKeyValues[0] = 0;
		}
	}
	virtual void VCollideUnload( vcollide_t *p ) {
		if (p) {
			delete[] p->solids;
			delete[] p->pKeyValues;
			memset(p, 0, sizeof(*p));
		}
	}
	virtual IVPhysicsKeyParser *VPhysicsKeyParserCreate( const char * ) { return new CVPhysicsKeyParserStub(); }
	virtual IVPhysicsKeyParser *VPhysicsKeyParserCreate( vcollide_t * ) { return new CVPhysicsKeyParserStub(); }
	virtual void VPhysicsKeyParserDestroy( IVPhysicsKeyParser *p ) { delete p; }
	virtual int CreateDebugMesh( CPhysCollide const *, Vector ** ) { return 0; }
	virtual void DestroyDebugMesh( int, Vector * ) {}
	virtual ICollisionQuery *CreateQueryModel( CPhysCollide * ) { return NULL; }
	virtual void DestroyQueryModel( ICollisionQuery * ) {}
	virtual IPhysicsCollision *ThreadContextCreate( void ) { return this; }
	virtual void ThreadContextDestroy( IPhysicsCollision * ) {}
	virtual CPhysCollide *CreateVirtualMesh( const virtualmeshparams_t & ) { return NULL; }
	virtual bool SupportsVirtualMesh() { return false; }
	virtual bool GetBBoxCacheSize( int *a, int *b ) { if (a) *a = 0; if (b) *b = 0; return false; }
	virtual CPolyhedron *PolyhedronFromConvex( CPhysConvex * const, bool ) { return NULL; }
	virtual void OutputDebugInfo( const CPhysCollide * ) {}
	virtual unsigned int ReadStat( int ) { return 0; }
	virtual float CollideGetRadius( const CPhysCollide * ) { return 0.0f; }
	virtual void *VCollideAllocUserData( vcollide_t *, size_t ) { return NULL; }
	virtual void VCollideFreeUserData( vcollide_t * ) {}
	virtual void VCollideCheck( vcollide_t *, const char * ) {}
	virtual bool TraceBoxAA( const Ray_t &ray, const CPhysCollide *, trace_t *ptr ) { ClearTraceNoHitRay(ray, ptr); return false; }
};

class CPhysicsSurfacePropsStub : public IPhysicsSurfaceProps
{
	surfacedata_t m_Default;
public:
	CPhysicsSurfacePropsStub() {
		memset(&m_Default, 0, sizeof(m_Default));
		m_Default.physics.density = 1000.0f;
		m_Default.physics.thickness = 0.0f;
		m_Default.physics.friction = 0.8f;
		m_Default.physics.elasticity = 0.2f;
		m_Default.physics.dampening = 0.0f;
	}
	virtual int ParseSurfaceData( const char *, const char * ) { return 1; }
	virtual int SurfacePropCount( void ) const { return 1; }
	virtual int GetSurfaceIndex( const char * ) const { return 0; }
	virtual void GetPhysicsProperties( int, float *d, float *t, float *f, float *e ) const {
		if (d) *d = 1000.0f;
		if (t) *t = 0.0f;
		if (f) *f = 0.5f;
		if (e) *e = 0.2f;
	}
	virtual surfacedata_t *GetSurfaceData( int ) { return &m_Default; }
	virtual const char *GetString( unsigned short ) const { return "default"; }
	virtual const char *GetPropName( int ) const { return "default"; }
	virtual void SetWorldMaterialIndexTable( int *, int ) {}
	virtual void GetPhysicsParameters( int, surfacephysicsparams_t *pOut ) const { if (pOut) *pOut = m_Default.physics; }
	virtual ISaveRestoreOps *GetMaterialIndexDataOps() const { return NULL; }
};

static CPhysicsStub g_Physics;
CPhysicsCollisionStub g_PhysicsCollision;
CPhysicsSurfacePropsStub g_PhysicsSurfaceProps;

EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CPhysicsStub, IPhysics, VPHYSICS_INTERFACE_VERSION, g_Physics );
EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CPhysicsCollisionStub, IPhysicsCollision, VPHYSICS_COLLISION_INTERFACE_VERSION, g_PhysicsCollision );
EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CPhysicsSurfacePropsStub, IPhysicsSurfaceProps, VPHYSICS_SURFACEPROPS_INTERFACE_VERSION, g_PhysicsSurfaceProps );
