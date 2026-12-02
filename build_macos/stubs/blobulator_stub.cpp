// Minimal Blobulator stub for Portal 2 macOS menu bringup.
#include "tier0/platform.h"
#include "mathlib/mathlib.h"

class IMatRenderContext;
class IMaterial;
struct ImpParticle;

namespace Blobulator
{
	struct BlobRenderInfo_t;

	float g_ExclusionXMin = 0.0f;
	float g_ExclusionXMax = 0.0f;
	float g_ExclusionYMin = 0.0f;
	float g_ExclusionYMax = 0.0f;
	float g_ExclusionZMin = 0.0f;
	float g_ExclusionZMax = 0.0f;

	void RenderBlob( bool, IMatRenderContext *, IMaterial *, const BlobRenderInfo_t &, const matrix3x4_t *, int, ImpParticle *, int ) {}
	void FrameUpdate( int ) {}
	void ShutdownBlob() {}
}
