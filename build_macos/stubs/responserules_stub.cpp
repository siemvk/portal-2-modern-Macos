// ResponseRules runtime implementation for Portal 2 macOS port.
#include "cbase.h"
#include "responserules/response_types.h"
#include "responserules/response_types_internal.h"
#include "responserules/rr_speechconcept.h"
#include "responserules/response_system.h"
#include "filesystem.h"
#include "tier1/utlbuffer.h"
#include <ctype.h>
#include <stdlib.h>

ConVar rr_debugresponses( "rr_debugresponses", "0" );

const char *SplitContext( const char *raw, char *key, int keylen, char *value, int valuelen, float *duration, const char *entireContext )
{
	if ( key && keylen > 0 ) key[0] = '\0';
	if ( value && valuelen > 0 ) value[0] = '\0';
	if ( duration ) *duration = 0.0f;
	if ( !raw || !*raw )
		return NULL;

	while ( *raw && ( *raw == ',' || V_isspace( (unsigned char)*raw ) ) )
		raw++;
	if ( !*raw )
		return NULL;

	const char *p = raw;
	int ki = 0;
	while ( *p && *p != ':' && *p != ',' )
	{
		if ( key && ki < keylen - 1 ) key[ki++] = *p;
		p++;
	}
	if ( key && keylen > 0 ) key[ki] = '\0';

	if ( *p == ':' )
	{
		p++;
		int vi = 0;
		while ( *p && *p != ':' && *p != ',' )
		{
			if ( value && vi < valuelen - 1 ) value[vi++] = *p;
			p++;
		}
		if ( value && valuelen > 0 ) value[vi] = '\0';

		if ( *p == ':' )
		{
			p++;
			char dbuf[32];
			int di = 0;
			while ( *p && *p != ',' )
			{
				if ( di < (int)sizeof(dbuf) - 1 ) dbuf[di++] = *p;
				p++;
			}
			dbuf[di] = '\0';
			if ( duration ) *duration = (float)atof( dbuf );
		}
	}

	while ( *p && ( *p == ',' || V_isspace( (unsigned char)*p ) ) )
		p++;
	return *p ? p : NULL;
}

namespace ResponseRules
{
	static CUtlSymbolTable &GetConceptSymbols()
	{
		static CUtlSymbolTable s_ConceptSymbols( 0, 32, true );
		return s_ConceptSymbols;
	}

	static CUtlSymbolTable &GetStringPool()
	{
		static CUtlSymbolTable s_StringPool( 0, 64, false );
		return s_StringPool;
	}

	static const char *DupString( const char *s )
	{
		if ( !s ) return NULL;
		return GetStringPool().String( GetStringPool().AddString( s ) );
	}

	static bool ParseFloatStrict( const char *s, float &out )
	{
		if ( !s || !*s ) return false;
		char *end = NULL;
		out = strtof( s, &end );
		if ( end == s ) return false;
		while ( *end && V_isspace( (unsigned char)*end ) ) end++;
		return *end == '\0';
	}

	// -------------------------------------------------------------------------
	// CriteriaSet
	// -------------------------------------------------------------------------
	CUtlSymbolTable CriteriaSet::sm_CriteriaSymbols( 0, 64, true );

	CriteriaSet::CriteriaSet() : m_Lookup( 0, 0, CritEntry_t::LessFunc ), m_nNumPrefixedContexts( 0 ), m_bOverrideOnAppend( true ) {}

	CriteriaSet::CriteriaSet( const CriteriaSet& src ) : m_Lookup( 0, 0, CritEntry_t::LessFunc ), m_nNumPrefixedContexts( src.m_nNumPrefixedContexts ), m_bOverrideOnAppend( src.m_bOverrideOnAppend )
	{
		Merge( &src );
	}

	CriteriaSet::CriteriaSet( const char *criteria, const char *value ) : m_Lookup( 0, 0, CritEntry_t::LessFunc ), m_nNumPrefixedContexts( 0 ), m_bOverrideOnAppend( true )
	{
		AppendCriteria( criteria, value );
	}

	CriteriaSet::CritSymbol_t CriteriaSet::ComputeCriteriaSymbol( const char *criteria )
	{
		if ( !criteria || !*criteria )
			return UTL_INVAL_SYMBOL;
		char lower[128];
		V_strncpy( lower, criteria, sizeof( lower ) );
		V_strlower( lower );
		return sm_CriteriaSymbols.AddString( lower );
	}

	void CriteriaSet::AppendCriteria( CritSymbol_t criteria, const char *value, float weight )
	{
		if ( !criteria.IsValid() )
			return;

		CritEntry_t search;
		search.criterianame = criteria;
		int idx = m_Lookup.Find( search );
		if ( idx != m_Lookup.InvalidIndex() )
		{
			if ( m_bOverrideOnAppend )
			{
				m_Lookup[idx].SetValue( value );
				m_Lookup[idx].weight = weight;
			}
			return;
		}

		CritEntry_t entry;
		entry.criterianame = criteria;
		entry.SetValue( value );
		entry.weight = weight;
		m_Lookup.Insert( entry );
	}

	void CriteriaSet::AppendCriteria( const char *criteria, const char *value, float weight )
	{
		AppendCriteria( ComputeCriteriaSymbol( criteria ), value, weight );
	}

	void CriteriaSet::AppendCriteria( const char *criteria, float value, float weight )
	{
		char buf[64];
		V_snprintf( buf, sizeof( buf ), "%g", value );
		AppendCriteria( ComputeCriteriaSymbol( criteria ), buf, weight );
	}

	void CriteriaSet::RemoveCriteria( const char *criteria )
	{
		int idx = FindCriterionIndex( criteria );
		if ( idx != m_Lookup.InvalidIndex() )
			m_Lookup.RemoveAt( idx );
	}

	void CriteriaSet::Describe() const {}

	int CriteriaSet::GetCount() const
	{
		return m_Lookup.Count();
	}

	int CriteriaSet::FindCriterionIndex( CritSymbol_t name ) const
	{
		if ( !name.IsValid() )
			return -1;
		CritEntry_t search;
		search.criterianame = name;
		int idx = m_Lookup.Find( search );
		return ( idx == m_Lookup.InvalidIndex() ) ? -1 : idx;
	}

	int CriteriaSet::FindCriterionIndex( const char *name ) const
	{
		return FindCriterionIndex( ComputeCriteriaSymbol( name ) );
	}

	const char *CriteriaSet::GetName( int index ) const
	{
		if ( !IsValidIndex( index ) ) return "";
		return sm_CriteriaSymbols.String( m_Lookup[index].criterianame );
	}

	CriteriaSet::CritSymbol_t CriteriaSet::GetNameSymbol( int index ) const
	{
		if ( !IsValidIndex( index ) ) return UTL_INVAL_SYMBOL;
		return m_Lookup[index].criterianame;
	}

	const char *CriteriaSet::GetValue( int index ) const
	{
		if ( !IsValidIndex( index ) ) return "";
		return m_Lookup[index].value;
	}

	float CriteriaSet::GetWeight( int index ) const
	{
		if ( !IsValidIndex( index ) ) return 1.0f;
		return m_Lookup[index].weight;
	}

	void CriteriaSet::Reset()
	{
		m_Lookup.RemoveAll();
		m_nNumPrefixedContexts = 0;
	}

	void CriteriaSet::WriteToEntity( CBaseEntity *pEntity ) {}

	void CriteriaSet::Merge( const CriteriaSet *otherCriteria )
	{
		if ( !otherCriteria ) return;
		for ( int i = otherCriteria->Head(); otherCriteria->IsValidIndex( i ); i = otherCriteria->Next( i ) )
		{
			AppendCriteria( otherCriteria->GetNameSymbol( i ), otherCriteria->GetValue( i ), otherCriteria->GetWeight( i ) );
		}
	}

	void CriteriaSet::Merge( const char *modifiers )
	{
		if ( !modifiers || !*modifiers ) return;
		const char *p = modifiers;
		char key[128], val[128];
		while ( p )
		{
			p = SplitContext( p, key, sizeof( key ), val, sizeof( val ), NULL, modifiers );
			if ( key[0] )
				AppendCriteria( key, val );
		}
	}

	int CriteriaSet::InterceptWorldSetContexts( CriteriaSet * RESTRICT pFrom, CriteriaSet * RESTRICT pSetOnWorld )
	{
		return 0;
	}

	// -------------------------------------------------------------------------
	// CRR_Response
	// -------------------------------------------------------------------------
	CRR_Response::CRR_Response()
	{
		memset( this, 0, sizeof( *this ) );
	}

	CRR_Response::CRR_Response( const CRR_Response &from )
	{
		memcpy( this, &from, sizeof( *this ) );
		m_szContext = NULL;
	}

	CRR_Response &CRR_Response::operator=( const CRR_Response &from )
	{
		if ( this != &from )
		{
			memcpy( this, &from, sizeof( *this ) );
			m_szContext = NULL;
		}
		return *this;
	}

	CRR_Response::~CRR_Response() {}

	void CRR_Response::Invalidate()
	{
		m_Type = RESPONSE_NONE;
		m_szResponseName[0] = '\0';
		m_szMatchingRule[0] = '\0';
	}

	void CRR_Response::Describe( const CriteriaSet * ) {}

	void CRR_Response::Init( ResponseType_t type, const char *responseName, const ResponseParams& responseparams, const char *matchingRule, const char *applyContext, bool bApplyContextToWorld )
	{
		m_Type = (byte)type;
		V_strncpy( m_szResponseName, responseName ? responseName : "", sizeof( m_szResponseName ) );
		V_strncpy( m_szMatchingRule, matchingRule ? matchingRule : "", sizeof( m_szMatchingRule ) );
		m_Params = responseparams;
		m_szContext = NULL;
		m_bApplyContextToWorld = bApplyContextToWorld;
	}

	const char *CRR_Response::DescribeResponse( ResponseType_t type )
	{
		switch ( type )
		{
		case RESPONSE_SPEAK: return "RESPONSE_SPEAK";
		case RESPONSE_SENTENCE: return "RESPONSE_SENTENCE";
		case RESPONSE_SCENE: return "RESPONSE_SCENE";
		case RESPONSE_RESPONSE: return "RESPONSE_RESPONSE";
		case RESPONSE_PRINT: return "RESPONSE_PRINT";
		case RESPONSE_ENTITYIO: return "RESPONSE_ENTITYIO";
		default: return "RESPONSE_NONE";
		}
	}

	void CRR_Response::GetName( char *buf, size_t buflen ) const
	{
		if ( buf && buflen ) V_strncpy( buf, m_szResponseName, (int)buflen );
	}

	void CRR_Response::GetResponse( char *buf, size_t buflen ) const
	{
		if ( buf && buflen ) V_strncpy( buf, m_szResponseName, (int)buflen );
	}

	float CRR_Response::GetPreDelay() const { return ( m_Params.flags & ResponseParams::RG_DELAYBEFORESPEAK ) ? m_Params.predelay.Random() : 0.0f; }
	bool CRR_Response::GetSpeakOnce() const { return ( m_Params.flags & ResponseParams::RG_SPEAKONCE ) != 0; }
	soundlevel_t CRR_Response::GetSoundLevel() const { return ( m_Params.flags & ResponseParams::RG_SOUNDLEVEL ) ? (soundlevel_t)m_Params.soundlevel : SNDLVL_TALKING; }
	float CRR_Response::GetWeaponDelay() const { return ( m_Params.flags & ResponseParams::RG_WEAPONDELAY ) ? m_Params.weapondelay.Random() : 0.0f; }
	float CRR_Response::GetRespeakDelay() const { return ( m_Params.flags & ResponseParams::RG_RESPEAKDELAY ) ? m_Params.respeakdelay.Random() : 0.0f; }
	bool CRR_Response::ShouldntUseScene() const { return ( m_Params.flags & ResponseParams::RG_DONT_USE_SCENE ) != 0; }
	bool CRR_Response::ShouldBreakOnNonIdle() const { return ( m_Params.flags & ResponseParams::RG_STOP_ON_NONIDLE ) != 0; }
	float CRR_Response::GetDelay() const { return ( m_Params.flags & ResponseParams::RG_DELAYAFTERSPEAK ) ? m_Params.delay.Random() : 0.0f; }

	// -------------------------------------------------------------------------
	// Internal structs
	// -------------------------------------------------------------------------
	const char *ResponseCopyString( const char *in )
	{
		return DupString( in );
	}

	Matcher::Matcher()
	{
		memset( this, 0, sizeof( *this ) );
		token = UTL_INVAL_SYMBOL;
		rawtoken = UTL_INVAL_SYMBOL;
	}

	Criteria::Criteria() : nameSym( UTL_INVAL_SYMBOL ), value( NULL ), required( false )
	{
		weight.SetFloat( 1.0f );
	}
	Criteria::Criteria( const Criteria& src ) : nameSym( src.nameSym ), value( src.value ), weight( src.weight ), required( src.required ), matcher( src.matcher )
	{
		subcriteria.CopyArray( src.subcriteria.Base(), src.subcriteria.Count() );
	}
	Criteria& Criteria::operator=( const Criteria& src )
	{
		if ( this != &src )
		{
			nameSym = src.nameSym;
			value = src.value;
			weight = src.weight;
			required = src.required;
			matcher = src.matcher;
			subcriteria.CopyArray( src.subcriteria.Base(), src.subcriteria.Count() );
		}
		return *this;
	}
	Criteria::~Criteria() {}

	ParserResponse::ParserResponse() : value( NULL ), depletioncount( 0 ), type( RESPONSE_NONE ), first( 0 ), last( 0 )
	{
		weight.SetFloat( 1.0f );
		params.m_pFollowup = NULL;
	}
	ParserResponse::ParserResponse( const ParserResponse& src ) : params( src.params ), value( src.value ), weight( src.weight ), depletioncount( src.depletioncount ), type( src.type ), first( src.first ), last( src.last ), m_followup( src.m_followup ) {}
	ParserResponse& ParserResponse::operator=( const ParserResponse& src )
	{
		if ( this != &src )
		{
			params = src.params;
			value = src.value;
			weight = src.weight;
			depletioncount = src.depletioncount;
			type = src.type;
			first = src.first;
			last = src.last;
			m_followup = src.m_followup;
		}
		return *this;
	}
	ParserResponse::~ParserResponse() {}

	Rule::Rule() : m_szContext( NULL ), m_nForceWeight( 0 ), m_bApplyContextToWorld( false ), m_bMatchOnce( false ), m_bEnabled( true ) {}
	Rule::Rule( const Rule& src ) : m_szContext( src.m_szContext ), m_nForceWeight( src.m_nForceWeight ), m_bApplyContextToWorld( src.m_bApplyContextToWorld ), m_bMatchOnce( src.m_bMatchOnce ), m_bEnabled( src.m_bEnabled )
	{
		m_Criteria.CopyArray( src.m_Criteria.Base(), src.m_Criteria.Count() );
		m_Responses.CopyArray( src.m_Responses.Base(), src.m_Responses.Count() );
	}
	Rule& Rule::operator=( const Rule& src )
	{
		if ( this != &src )
		{
			m_szContext = src.m_szContext;
			m_nForceWeight = src.m_nForceWeight;
			m_bApplyContextToWorld = src.m_bApplyContextToWorld;
			m_bMatchOnce = src.m_bMatchOnce;
			m_bEnabled = src.m_bEnabled;
			m_Criteria.CopyArray( src.m_Criteria.Base(), src.m_Criteria.Count() );
			m_Responses.CopyArray( src.m_Responses.Base(), src.m_Responses.Count() );
		}
		return *this;
	}
	Rule::~Rule() {}

	ResponseRulePartition::ResponseRulePartition() {}
	ResponseRulePartition::~ResponseRulePartition() { RemoveAll(); }
	void ResponseRulePartition::RemoveAll()
	{
		for ( int b = 0; b < N_RESPONSE_PARTITIONS; ++b )
		{
			FOR_EACH_MAP_FAST( m_RuleParts[b], i )
			{
				delete m_RuleParts[b][i];
			}
			m_RuleParts[b].RemoveAll();
		}
	}
	const char *ResponseRulePartition::GetElementName( const tIndex &i ) const
	{
		int b = BucketFromIdx( i );
		unsigned int e = PartFromIdx( i );
		if ( b < 0 || b >= N_RESPONSE_PARTITIONS || !m_RuleParts[b].IsValidIndex( e ) )
			return "";
		return m_RuleParts[b].GetElementName( e );
	}
	ResponseRulePartition::tRuleDict &ResponseRulePartition::GetDictForRule( CResponseSystem *pSystem, Rule *pRule )
	{
		return m_RuleParts[0];
	}

	IEngineEmulator *IEngineEmulator::Get() { return s_pSingleton; }

	// -------------------------------------------------------------------------
	// CRR_Concept
	// -------------------------------------------------------------------------
	CRR_Concept::CRR_Concept( const char *fromString )
	{
		m_iConcept = ( fromString && *fromString ) ? GetConceptSymbols().AddString( fromString ) : CUtlSymbol( UTL_INVAL_SYMBOL );
	}
	const char *CRR_Concept::GetStringConcept() const
	{
		return m_iConcept.IsValid() ? GetConceptSymbols().String( m_iConcept ) : "";
	}
	const char *CRR_Concept::GetStringForGenericId( tGenericId genericId )
	{
		return genericId.IsValid() ? GetConceptSymbols().String( genericId ) : "";
	}
	CRR_Concept &CRR_Concept::operator=( const char *fromString )
	{
		m_iConcept = ( fromString && *fromString ) ? GetConceptSymbols().AddString( fromString ) : CUtlSymbol( UTL_INVAL_SYMBOL );
		return *this;
	}

	// -------------------------------------------------------------------------
	// CResponseSystem
	// -------------------------------------------------------------------------
	CResponseSystem::ExcludeList_t CResponseSystem::m_DebugExcludeList;

	CResponseSystem::CResponseSystem() : m_pParseRuleName( NULL ), m_bParseRuleValid( false ), m_bUnget( false ), m_bCustomManagable( false ) {}
	CResponseSystem::~CResponseSystem() { Clear(); }

	void CResponseSystem::Clear()
	{
		m_Responses.RemoveAll();
		m_Criteria.RemoveAll();
		m_RulePartitions.RemoveAll();
		m_Enumerations.RemoveAll();
		m_IncludedFiles.FreeAll();
		m_ScriptStack.RemoveAll();
	}

	void CResponseSystem::ResetResponseGroups()
	{
		for ( int i = 0; i < (int)m_Responses.Count(); ++i )
		{
			m_Responses[i].ResetDepletionCount();
			m_Responses[i].SetEnabled( true );
		}
	}

	static bool MatchCriterion( const Criteria &c, const CriteriaSet &set )
	{
		const char *keyStr = CriteriaSet::SymbolToStr( c.nameSym );
		if ( !keyStr || !*keyStr )
			return false;

		// Handle operator suffix on key name (e.g. "randomnum<" "25" or "randomnum>=" "25")
		char cleanKey[128];
		char keyOp[4] = { 0 };
		V_strncpy( cleanKey, keyStr, sizeof( cleanKey ) );
		int klen = V_strlen( cleanKey );
		if ( klen >= 2 && ( ( cleanKey[klen-2] == '<' && cleanKey[klen-1] == '=' ) ||
		                    ( cleanKey[klen-2] == '>' && cleanKey[klen-1] == '=' ) ||
		                    ( cleanKey[klen-2] == '!' && cleanKey[klen-1] == '=' ) ) )
		{
			keyOp[0] = cleanKey[klen-2];
			keyOp[1] = cleanKey[klen-1];
			cleanKey[klen-2] = '\0';
		}
		else if ( klen >= 1 && ( cleanKey[klen-1] == '<' || cleanKey[klen-1] == '>' ) )
		{
			keyOp[0] = cleanKey[klen-1];
			cleanKey[klen-1] = '\0';
		}

		const char *want = c.value ? c.value : "";
		char valOp[4] = { 0 };
		if ( keyOp[0] )
		{
			V_strncpy( valOp, keyOp, sizeof( valOp ) );
		}
		else if ( ( want[0] == '!' && want[1] == '=' ) || ( want[0] == '<' && want[1] == '=' ) || ( want[0] == '>' && want[1] == '=' ) )
		{
			valOp[0] = want[0];
			valOp[1] = want[1];
			want += 2;
		}
		else if ( want[0] == '<' || want[0] == '>' )
		{
			valOp[0] = want[0];
			want += 1;
		}

		int idx = set.FindCriterionIndex( cleanKey );
		const char *actual = ( idx >= 0 ) ? set.GetValue( idx ) : NULL;

		// For !=, missing criterion counts as not equal
		if ( V_strcmp( valOp, "!=" ) == 0 )
		{
			if ( !actual ) return true;
			float fa, fw;
			if ( ParseFloatStrict( actual, fa ) && ParseFloatStrict( want, fw ) )
				return fa != fw;
			return V_stricmp( actual, want ) != 0;
		}

		if ( !actual )
			return false;

		if ( valOp[0] )
		{
			float fa, fw;
			if ( !ParseFloatStrict( actual, fa ) || !ParseFloatStrict( want, fw ) )
				return false;
			if ( V_strcmp( valOp, "<" ) == 0 ) return fa < fw;
			if ( V_strcmp( valOp, "<=" ) == 0 ) return fa <= fw;
			if ( V_strcmp( valOp, ">" ) == 0 ) return fa > fw;
			if ( V_strcmp( valOp, ">=" ) == 0 ) return fa >= fw;
			return false;
		}

		float fa, fw;
		if ( ParseFloatStrict( actual, fa ) && ParseFloatStrict( want, fw ) )
			return fa == fw;
		return V_stricmp( actual, want ) == 0;
	}

	static bool IsSameLineToken( const char *p )
	{
		if ( !p ) return false;
		while ( *p && *p != '\n' && *p != '\r' )
		{
			if ( *p == '/' && p[1] == '/' ) return false;
			if ( !V_isspace( (unsigned char)*p ) ) return true;
			p++;
		}
		return false;
	}

	static const char *NextTok( const char *p, char *tok, int toklen )
	{
		return IEngineEmulator::Get()->ParseFile( p, tok, toklen );
	}

	void CResponseSystem::LoadRuleSet( const char *setname )
	{
		if ( !setname || !*setname )
			return;
		IFileSystem *fs = IEngineEmulator::Get()->GetFilesystem();
		if ( !fs )
			return;

		char fullpath[MAX_PATH];
		if ( !fs->FileExists( setname, "GAME" ) )
		{
			V_snprintf( fullpath, sizeof( fullpath ), "scripts/%s", setname );
			if ( !fs->FileExists( fullpath, "GAME" ) )
				return;
		}
		else
		{
			V_strncpy( fullpath, setname, sizeof( fullpath ) );
		}

		if ( m_IncludedFiles.Find( fullpath ) != NULL )
			return;
		m_IncludedFiles.Allocate( fullpath );

		CUtlBuffer buf( 0, 0, CUtlBuffer::TEXT_BUFFER );
		if ( !fs->ReadFile( fullpath, "GAME", buf ) )
			return;
		buf.PutChar( '\0' );

		const char *p = (const char *)buf.Base();
		char tok[512];
		while ( ( p = NextTok( p, tok, sizeof( tok ) ) ) != NULL )
		{
			if ( V_stricmp( tok, "#include" ) == 0 )
			{
				p = NextTok( p, tok, sizeof( tok ) );
				if ( p )
					LoadRuleSet( tok );
			}
			else if ( V_stricmp( tok, "criterion" ) == 0 )
			{
				char cname[128], ckey[128], cval[128];
				p = NextTok( p, cname, sizeof( cname ) );
				if ( !p ) break;
				p = NextTok( p, ckey, sizeof( ckey ) );
				if ( !p ) break;
				p = NextTok( p, cval, sizeof( cval ) );
				if ( !p ) break;

				Criteria c;
				c.nameSym = CriteriaSet::ComputeCriteriaSymbol( ckey );
				c.value = DupString( cval );
				c.weight.SetFloat( 1.0f );
				c.required = false;

				while ( IsSameLineToken( p ) )
				{
					char opt[128];
					const char *nextp = NextTok( p, opt, sizeof( opt ) );
					if ( !nextp ) break;
					p = nextp;
					if ( V_stricmp( opt, "required" ) == 0 )
					{
						c.required = true;
					}
					else if ( V_stricmp( opt, "weight" ) == 0 && IsSameLineToken( p ) )
					{
						char wbuf[64];
						p = NextTok( p, wbuf, sizeof( wbuf ) );
						c.weight.SetFloat( (float)atof( wbuf ) );
					}
				}

				int existing = m_Criteria.Find( cname );
				if ( existing != m_Criteria.InvalidIndex() )
					m_Criteria[existing] = c;
				else
					m_Criteria.Insert( cname, c );
			}
			else if ( V_stricmp( tok, "response" ) == 0 )
			{
				char rname[128];
				p = NextTok( p, rname, sizeof( rname ) );
				if ( !p ) break;

				ResponseGroup rg;
				const char *peek = p;
				char nextTok[512];
				const char *afterPeek = NextTok( peek, nextTok, sizeof( nextTok ) );
				if ( afterPeek && V_strcmp( nextTok, "{" ) == 0 )
				{
					p = afterPeek;
					while ( ( p = NextTok( p, tok, sizeof( tok ) ) ) != NULL )
					{
						if ( V_strcmp( tok, "}" ) == 0 )
							break;

						ResponseType_t rtype = RESPONSE_NONE;
						if ( V_stricmp( tok, "scene" ) == 0 ) rtype = RESPONSE_SCENE;
						else if ( V_stricmp( tok, "speak" ) == 0 ) rtype = RESPONSE_SPEAK;
						else if ( V_stricmp( tok, "sentence" ) == 0 ) rtype = RESPONSE_SENTENCE;
						else if ( V_stricmp( tok, "response" ) == 0 ) rtype = RESPONSE_RESPONSE;
						else if ( V_stricmp( tok, "print" ) == 0 ) rtype = RESPONSE_PRINT;

						if ( rtype != RESPONSE_NONE )
						{
							char val[256];
							p = NextTok( p, val, sizeof( val ) );
							if ( !p ) break;

							ParserResponse pr;
							pr.type = (byte)rtype;
							pr.value = DupString( val );
							pr.weight.SetFloat( 1.0f );

							while ( IsSameLineToken( p ) )
							{
								char opt[128];
								p = NextTok( p, opt, sizeof( opt ) );
								if ( !p ) break;
								if ( V_stricmp( opt, "then" ) == 0 )
								{
									char target[64], conceptName[128], ctx[128], delayBuf[64];
									p = NextTok( p, target, sizeof( target ) );
									if ( !p ) break;
									p = NextTok( p, conceptName, sizeof( conceptName ) );
									if ( !p ) break;
									p = NextTok( p, ctx, sizeof( ctx ) );
									if ( !p ) break;
									p = NextTok( p, delayBuf, sizeof( delayBuf ) );
									if ( !p ) break;
									pr.m_followup.followup_target = DupString( target );
									pr.m_followup.followup_concept = DupString( conceptName );
									pr.m_followup.followup_contexts = DupString( ctx );
									pr.m_followup.followup_delay = (float)atof( delayBuf );
								}
								else if ( V_stricmp( opt, "weight" ) == 0 && IsSameLineToken( p ) )
								{
									char wbuf[64];
									p = NextTok( p, wbuf, sizeof( wbuf ) );
									pr.weight.SetFloat( (float)atof( wbuf ) );
								}
								else if ( V_stricmp( opt, "speakonce" ) == 0 )
								{
									pr.params.flags |= ResponseParams::RG_SPEAKONCE;
								}
							}
							rg.group.AddToTail( pr );
						}
					}
				}

				int existing = m_Responses.Find( rname );
				if ( existing != m_Responses.InvalidIndex() )
					m_Responses[existing] = rg;
				else
					m_Responses.Insert( rname, rg );
			}
			else if ( V_stricmp( tok, "rule" ) == 0 )
			{
				char ruleName[128];
				p = NextTok( p, ruleName, sizeof( ruleName ) );
				if ( !p ) break;
				p = NextTok( p, tok, sizeof( tok ) ); // "{"
				if ( !p || V_strcmp( tok, "{" ) != 0 ) continue;

				Rule *rule = new Rule();
				while ( ( p = NextTok( p, tok, sizeof( tok ) ) ) != NULL )
				{
					if ( V_strcmp( tok, "}" ) == 0 )
						break;
					if ( V_stricmp( tok, "criteria" ) == 0 )
					{
						while ( IsSameLineToken( p ) )
						{
							char cname[128];
							p = NextTok( p, cname, sizeof( cname ) );
							if ( !p ) break;
							int cidx = m_Criteria.Find( cname );
							if ( cidx != m_Criteria.InvalidIndex() )
								rule->m_Criteria.AddToTail( (unsigned short)cidx );
						}
					}
					else if ( V_stricmp( tok, "response" ) == 0 )
					{
						while ( IsSameLineToken( p ) )
						{
							char rname[128];
							p = NextTok( p, rname, sizeof( rname ) );
							if ( !p ) break;
							int ridx = m_Responses.Find( rname );
							if ( ridx != m_Responses.InvalidIndex() )
								rule->m_Responses.AddToTail( (unsigned short)ridx );
						}
					}
					else if ( V_stricmp( tok, "matchonce" ) == 0 )
					{
						rule->m_bMatchOnce = true;
					}
				}

				m_RulePartitions.GetDictForRule( this, rule ).Insert( ruleName, rule );
			}
		}
	}

	bool CResponseSystem::FindBestResponse( const CriteriaSet& set, CRR_Response& response, IResponseFilter *pFilter )
	{
		float bestScore = 0.0f;
		CUtlVector<ResponseRulePartition::tIndex> bestRules;

		for ( ResponseRulePartition::tIndex idx = m_RulePartitions.First();
		      m_RulePartitions.IsValid( idx );
		      idx = m_RulePartitions.Next( idx ) )
		{
			Rule &rule = m_RulePartitions[idx];
			if ( !rule.IsEnabled() || rule.m_Responses.Count() == 0 )
				continue;

			float score = 0.0f;
			bool failed = false;
			for ( int i = 0; i < rule.m_Criteria.Count(); ++i )
			{
				int cidx = rule.m_Criteria[i];
				if ( !m_Criteria.IsValidIndex( cidx ) )
					continue;
				const Criteria &c = m_Criteria[cidx];
				if ( MatchCriterion( c, set ) )
				{
					score += c.weight.GetFloat();
				}
				else if ( c.required )
				{
					failed = true;
					break;
				}
			}

			if ( failed || score <= 0.0f )
				continue;

			if ( score > bestScore )
			{
				bestScore = score;
				bestRules.RemoveAll();
				bestRules.AddToTail( idx );
			}
			else if ( score == bestScore )
			{
				bestRules.AddToTail( idx );
			}
		}

		if ( bestRules.Count() == 0 )
			return false;

		ResponseRulePartition::tIndex chosenRuleIdx = bestRules[ RandomInt( 0, bestRules.Count() - 1 ) ];
		Rule &chosenRule = m_RulePartitions[chosenRuleIdx];
		int rgroupIdx = chosenRule.m_Responses[ RandomInt( 0, chosenRule.m_Responses.Count() - 1 ) ];
		if ( !m_Responses.IsValidIndex( rgroupIdx ) )
			return false;

		ResponseGroup &rg = m_Responses[rgroupIdx];
		if ( rg.group.Count() == 0 )
			return false;

		CUtlVector<int> validIndices;
		for ( int i = 0; i < rg.group.Count(); ++i )
		{
			ParserResponse &pr = rg.group[i];
			if ( !pFilter || pFilter->IsValidResponse( (ResponseType_t)pr.type, pr.value ) )
				validIndices.AddToTail( i );
		}

		if ( validIndices.Count() == 0 )
			return false;

		ParserResponse &picked = rg.group[ validIndices[ RandomInt( 0, validIndices.Count() - 1 ) ] ];
		ResponseParams params = picked.params;
		params.m_pFollowup = picked.m_followup.IsValid() ? &picked.m_followup : NULL;

		response.Init( (ResponseType_t)picked.type, picked.value, params, m_RulePartitions.GetElementName( chosenRuleIdx ), chosenRule.GetContext(), chosenRule.IsApplyContextToWorld() );
		response.SetMatchScore( bestScore );
		if ( chosenRule.IsMatchOnce() )
			chosenRule.Disable();
		return true;
	}

	void CResponseSystem::GetAllResponses( CUtlVector<CRR_Response> * ) {}
	void CResponseSystem::DumpRules() {}
	void CResponseSystem::CopyRuleFrom( Rule *, ResponseRulePartition::tIndex, CResponseSystem * ) {}
	float CResponseSystem::LookForCriteria( const CriteriaSet &, int ) { return 0.0f; }
}
