// Minimal ResponseRules runtime stub for Portal 2 macOS bringup.
#include "cbase.h"
#include "responserules/response_types.h"
#include "responserules/response_types_internal.h"
#include "responserules/rr_speechconcept.h"
#include "responserules/response_system.h"

ConVar rr_debugresponses( "rr_debugresponses", "0" );

const char *SplitContext( const char *raw, char *key, int keylen, char *value, int valuelen, float *duration, const char *entireContext )
{
	if ( key && keylen > 0 ) key[0] = '\0';
	if ( value && valuelen > 0 ) value[0] = '\0';
	if ( duration ) *duration = 0.0f;
	return NULL;
}

namespace ResponseRules
{
	CUtlSymbolTable CriteriaSet::sm_CriteriaSymbols;

	CriteriaSet::CriteriaSet() : m_Lookup( 0, 0, CritEntry_t::LessFunc ), m_nNumPrefixedContexts( 0 ), m_bOverrideOnAppend( true ) {}
	CriteriaSet::CriteriaSet( const CriteriaSet& src ) : m_Lookup( 0, 0, CritEntry_t::LessFunc ), m_nNumPrefixedContexts( src.m_nNumPrefixedContexts ), m_bOverrideOnAppend( src.m_bOverrideOnAppend ) {}
	CriteriaSet::CriteriaSet( const char *criteria, const char *value ) : m_Lookup( 0, 0, CritEntry_t::LessFunc ), m_nNumPrefixedContexts( 0 ), m_bOverrideOnAppend( true ) {}
	CriteriaSet::CritSymbol_t CriteriaSet::ComputeCriteriaSymbol( const char *criteria ) { return sm_CriteriaSymbols.AddString( criteria ? criteria : "" ); }
	void CriteriaSet::AppendCriteria( CritSymbol_t criteria, const char *value, float weight ) {}
	void CriteriaSet::AppendCriteria( const char *criteria, const char *value, float weight ) {}
	void CriteriaSet::AppendCriteria( const char *criteria, float value, float weight ) {}
	void CriteriaSet::RemoveCriteria( const char *criteria ) {}
	void CriteriaSet::Describe() const {}
	int CriteriaSet::GetCount() const { return 0; }
	int CriteriaSet::FindCriterionIndex( CritSymbol_t name ) const { return -1; }
	int CriteriaSet::FindCriterionIndex( const char *name ) const { return -1; }
	const char *CriteriaSet::GetName( int index ) const { return ""; }
	CriteriaSet::CritSymbol_t CriteriaSet::GetNameSymbol( int index ) const { return UTL_INVAL_SYMBOL; }
	const char *CriteriaSet::GetValue( int index ) const { return ""; }
	float CriteriaSet::GetWeight( int index ) const { return 1.0f; }
	void CriteriaSet::Reset() { m_Lookup.RemoveAll(); m_nNumPrefixedContexts = 0; }
	void CriteriaSet::WriteToEntity( CBaseEntity *pEntity ) {}
	void CriteriaSet::Merge( const CriteriaSet *otherCriteria ) {}
	void CriteriaSet::Merge( const char *modifiers ) {}
	int CriteriaSet::InterceptWorldSetContexts( CriteriaSet * RESTRICT pFrom, CriteriaSet * RESTRICT pSetOnWorld ) { return 0; }

	CRR_Response::CRR_Response() { memset( this, 0, sizeof( *this ) ); }
	CRR_Response::CRR_Response( const CRR_Response &from ) { memcpy( this, &from, sizeof( *this ) ); m_szContext = NULL; }
	CRR_Response &CRR_Response::operator=( const CRR_Response &from ) { if ( this != &from ) { memcpy( this, &from, sizeof( *this ) ); m_szContext = NULL; } return *this; }
	CRR_Response::~CRR_Response() {}
	void CRR_Response::Invalidate() { m_Type = RESPONSE_NONE; }
	void CRR_Response::Describe( const CriteriaSet * ) {}
	void CRR_Response::Init( ResponseType_t type, const char *responseName, const ResponseParams& responseparams, const char *matchingRule, const char *applyContext, bool bApplyContextToWorld ) { m_Type = type; m_Params = responseparams; }
	const char *CRR_Response::DescribeResponse( ResponseType_t type ) { return "RESPONSE_NONE"; }
	void CRR_Response::GetName( char *buf, size_t buflen ) const { if ( buf && buflen ) buf[0] = '\0'; }
	void CRR_Response::GetResponse( char *buf, size_t buflen ) const { if ( buf && buflen ) buf[0] = '\0'; }
	float CRR_Response::GetPreDelay() const { return 0.0f; }
	bool CRR_Response::GetSpeakOnce() const { return false; }
	soundlevel_t CRR_Response::GetSoundLevel() const { return SNDLVL_NORM; }
	float CRR_Response::GetWeaponDelay() const { return 0.0f; }
	float CRR_Response::GetRespeakDelay() const { return 0.0f; }
	bool CRR_Response::ShouldntUseScene() const { return false; }
	bool CRR_Response::ShouldBreakOnNonIdle() const { return false; }
	float CRR_Response::GetDelay() const { return 0.0f; }

	ParserResponse::~ParserResponse() {}
	Criteria::~Criteria() {}
	ResponseRulePartition::ResponseRulePartition() {}
	ResponseRulePartition::~ResponseRulePartition() {}

	IEngineEmulator *IEngineEmulator::Get() { return s_pSingleton; }

	CRR_Concept::CRR_Concept( const char *fromString ) { m_iConcept = UTL_INVAL_SYMBOL; }
	const char *CRR_Concept::GetStringConcept() const { return ""; }
	const char *CRR_Concept::GetStringForGenericId( tGenericId genericId ) { return ""; }
	CRR_Concept &CRR_Concept::operator=( const char *fromString ) { return *this; }

	CResponseSystem::ExcludeList_t CResponseSystem::m_DebugExcludeList;
	CResponseSystem::CResponseSystem() : m_pParseRuleName( NULL ) {}
	CResponseSystem::~CResponseSystem() {}
	bool CResponseSystem::FindBestResponse( const CriteriaSet&, CRR_Response&, IResponseFilter * ) { return false; }
	void CResponseSystem::GetAllResponses( CUtlVector<CRR_Response> * ) {}
	void CResponseSystem::DumpRules() {}
	void CResponseSystem::LoadRuleSet( const char * ) {}
	void CResponseSystem::Clear() {}
	void CResponseSystem::CopyRuleFrom( Rule *, ResponseRulePartition::tIndex, CResponseSystem * ) {}
	float CResponseSystem::LookForCriteria( const CriteriaSet &, int ) { return 0.0f; }
	void CResponseSystem::ResetResponseGroups() {}
}
