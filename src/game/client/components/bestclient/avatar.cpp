#include <game/client/components/bestclient/bestclient.h>
#include <game/client/components/bestclient/fx/own_tee.h>
#include <game/client/components/bestclient/ui_theme/style.h>
#include <game/client/components/menus.h>
#include <game/client/gameclient.h>
#include <game/client/ui.h>
#include <game/localization.h>

#include <engine/graphics.h>
#include <engine/shared/config.h>

#include <base/color.h>
#include <base/math.h>
#include <base/str.h>

#include <algorithm>
#include <cmath>

// Avatar editor: a dress-up room for the local tee.
// Everything is drawn procedurally — no assets, no shaders, no server-side effects.

namespace
{
constexpr int AVATAR_ITEMS = 30;
constexpr int AVATAR_FAMILIES = 6;

ColorRGBA AcColor(int Item, float Light, float Alpha = 1.0f)
{
	const float Hue = fmodf((Item - 1) / (float)AVATAR_ITEMS + 0.035f * (Item % 3), 1.0f);
	return color_cast<ColorRGBA>(ColorHSLA(Hue, 0.82f, Light, Alpha));
}

ColorRGBA AcMix(ColorRGBA A, ColorRGBA B, float T)
{
	T = std::clamp(T, 0.0f, 1.0f);
	return ColorRGBA(
		A.r + (B.r - A.r) * T,
		A.g + (B.g - A.g) * T,
		A.b + (B.b - A.b) * T,
		A.a + (B.a - A.a) * T);
}

ColorRGBA AcAlpha(ColorRGBA C, float Alpha)
{
	C.a = Alpha;
	return C;
}

vec2 AcBezier(vec2 P0, vec2 P1, vec2 P2, vec2 P3, float T)
{
	const float U = 1.0f - T;
	return P0 * (U * U * U) + P1 * (3.0f * U * U * T) + P2 * (3.0f * U * T * T) + P3 * (T * T * T);
}

vec2 AcPerp(vec2 Dir)
{
	return vec2(-Dir.y, Dir.x);
}

void AcQuad(IGraphics *pG, vec2 A, vec2 B, vec2 C, vec2 D, ColorRGBA CA, ColorRGBA CB, ColorRGBA CC, ColorRGBA CD)
{
	pG->SetColor4(CA, CB, CC, CD);
	IGraphics::CFreeformItem Q(A, B, C, D);
	pG->QuadsDrawFreeform(&Q, 1);
}

void AcQuadFlat(IGraphics *pG, vec2 A, vec2 B, vec2 C, vec2 D, ColorRGBA Col)
{
	AcQuad(pG, A, B, C, D, Col, Col, Col, Col);
}

void AcLine(IGraphics *pG, vec2 A, vec2 B, float Width, ColorRGBA Col)
{
	const vec2 Dir = normalize(B - A);
	const vec2 P = AcPerp(Dir) * Width;
	AcQuadFlat(pG, A + P, A - P, B - P, B + P, Col);
}

void AcDot(IGraphics *pG, vec2 P, float Radius, ColorRGBA Col, int Segments = 10)
{
	pG->SetColor(Col);
	pG->DrawCircle(P.x, P.y, Radius, Segments);
}

// ---------------------------------------------------------------- wings ---
// Six families (Angel, Demon, Fairy, Dragon, Frost, Rainbow), five shades each.
void AcWingPalette(int Item, float Time, ColorRGBA &Root, ColorRGBA &Mid, ColorRGBA &Tip, ColorRGBA &Shade)
{
	const int Family = std::clamp((Item - 1) / 5, 0, AVATAR_FAMILIES - 1);
	const int Variant = (Item - 1) % 5;
	switch(Family)
	{
	case 1: // Demon — blackened red with ember tips
		Root = ColorRGBA(0.22f, 0.02f, 0.03f, 1.0f);
		Mid = ColorRGBA(0.62f + Variant * 0.03f, 0.06f, 0.07f, 1.0f);
		Tip = ColorRGBA(1.0f, 0.42f + Variant * 0.04f, 0.10f, 1.0f);
		Shade = ColorRGBA(0.06f, 0.0f, 0.01f, 1.0f);
		break;
	case 2: // Fairy
		Root = AcColor(Item, 0.28f);
		Mid = AcColor(Item, 0.58f);
		Tip = ColorRGBA(1.0f, 0.82f, 0.98f, 1.0f);
		Shade = AcColor(Item, 0.10f);
		break;
	case 3: // Dragon
		Root = ColorRGBA(0.04f, 0.13f, 0.07f, 1.0f);
		Mid = ColorRGBA(0.16f, 0.42f + Variant * 0.03f, 0.16f, 1.0f);
		Tip = ColorRGBA(0.95f, 0.74f, 0.22f, 1.0f);
		Shade = ColorRGBA(0.01f, 0.04f, 0.02f, 1.0f);
		break;
	case 4: // Frost
		Root = ColorRGBA(0.10f, 0.26f, 0.50f, 1.0f);
		Mid = ColorRGBA(0.48f, 0.78f, 1.0f, 1.0f);
		Tip = ColorRGBA(0.96f, 1.0f, 1.0f, 1.0f);
		Shade = ColorRGBA(0.03f, 0.08f, 0.18f, 1.0f);
		break;
	case 5: // Rainbow — slowly shifting hue
	{
		const float H = fmodf(Time * 0.06f, 1.0f);
		Root = color_cast<ColorRGBA>(ColorHSLA(H, 0.88f, 0.34f));
		Mid = color_cast<ColorRGBA>(ColorHSLA(fmodf(H + 0.16f, 1.0f), 0.95f, 0.60f));
		Tip = color_cast<ColorRGBA>(ColorHSLA(fmodf(H + 0.36f, 1.0f), 0.90f, 0.82f));
		Shade = AcAlpha(Root, 1.0f);
		break;
	}
	default: // Angel
		Root = ColorRGBA(0.68f, 0.64f, 0.66f, 1.0f);
		Mid = ColorRGBA(0.94f, 0.91f, 0.88f, 1.0f);
		Tip = ColorRGBA(1.0f, 1.0f, 1.0f, 1.0f);
		Shade = ColorRGBA(0.24f, 0.22f, 0.28f, 1.0f);
		break;
	}
	// The five variants of a family differ in brightness and tint.
	const float VariantLight = 0.92f + Variant * 0.025f;
	Root.r *= VariantLight;
	Root.g *= VariantLight;
	Root.b *= VariantLight;
	Mid.r *= VariantLight;
	Mid.g *= VariantLight;
	Mid.b *= VariantLight;
}

void AcDrawWingSide(IGraphics *pG, vec2 Pos, int Side, int Item, float Scale, float Flap, float Time, float Alpha)
{
	ColorRGBA Root, Mid, Tip, Shade;
	AcWingPalette(Item, Time, Root, Mid, Tip, Shade);
	const int Family = std::clamp((Item - 1) / 5, 0, AVATAR_FAMILIES - 1);

	// Both wings use exactly the same geometry, only mirrored.
	const vec2 Shoulder = Pos + vec2(Side * 5.0f * Scale, -7.0f * Scale);
	const vec2 P1 = Shoulder + vec2(Side * 23.0f * Scale, (-15.0f - Flap * 17.0f) * Scale);
	const vec2 P2 = Shoulder + vec2(Side * 56.0f * Scale, (-29.0f - Flap * 11.0f) * Scale);
	const vec2 P3 = Shoulder + vec2(Side * 90.0f * Scale, (-17.0f + Flap * 19.0f) * Scale);

	struct SRow
	{
		int m_Count;
		float m_U0;
		float m_U1;
		float m_Len0;
		float m_Len1;
		float m_Width;
	};
	static const SRow s_aRows[4] = {
		{13, 0.30f, 1.00f, 34.0f, 66.0f, 4.6f}, // primaries
		{11, 0.06f, 0.82f, 22.0f, 40.0f, 3.8f}, // secondaries
		{9, 0.02f, 0.58f, 14.0f, 24.0f, 3.1f},  // coverts
		{7, 0.01f, 0.42f, 9.0f, 15.0f, 2.6f},   // down
	};

	for(int Row = 0; Row < 4; ++Row)
	{
		const SRow &R = s_aRows[Row];
		for(int i = 0; i < R.m_Count; ++i)
		{
			const float T = R.m_Count > 1 ? (float)i / (float)(R.m_Count - 1) : 0.0f;
			const float U = mix(R.m_U0, R.m_U1, T);
			const float Rnd = sinf(i * 12.9898f + Row * 37.719f + U * 78.233f + Item) * 0.5f + 0.5f;
			const float Len = mix(R.m_Len0, R.m_Len1, U) * Scale * (0.90f + Rnd * 0.20f);
			const vec2 FeatherRoot = AcBezier(Shoulder, P1, P2, P3, U) + vec2(Side * 1.5f, 3.0f + Row * 1.2f) * Scale;

			vec2 Dir = normalize(vec2(Side * (0.30f + 0.92f * U), 0.96f - 0.62f * U));
			const float Rot = -Side * Flap * (0.20f + 0.14f * U);
			const float C = cosf(Rot);
			const float S = sinf(Rot);
			Dir = vec2(Dir.x * C - Dir.y * S, Dir.x * S + Dir.y * C);
			const vec2 P = AcPerp(Dir);
			const float Curl = -Side * Len * (0.05f + 0.09f * U) * (0.6f + 0.4f * Rnd);
			const vec2 MidPoint = FeatherRoot + Dir * (Len * 0.55f) + P * (Curl * 0.35f);
			const vec2 TipPoint = FeatherRoot + Dir * Len + P * Curl;
			const float W0 = R.m_Width * Scale * (0.85f + Rnd * 0.30f);
			const float W1 = W0 * 0.78f;
			const float W2 = W0 * 0.15f;

			// Soft contact shadow — gives the layered feathers real depth, no glow.
			const vec2 Off = vec2(Side * 2.0f, 3.0f) * Scale;
			const ColorRGBA Sh = AcAlpha(Shade, Alpha * (Row == 0 ? 0.34f : 0.24f));
			AcQuadFlat(pG, FeatherRoot + Off + P * W0, FeatherRoot + Off - P * W0, MidPoint + Off - P * W1, MidPoint + Off + P * W1, Sh);
			AcQuadFlat(pG, MidPoint + Off + P * W1, MidPoint + Off - P * W1, TipPoint + Off - P * W2, TipPoint + Off + P * W2, Sh);

			const float RowLight = 0.86f + Row * 0.045f;
			const ColorRGBA C0 = AcAlpha(ColorRGBA(Root.r * RowLight, Root.g * RowLight, Root.b * RowLight, 1.0f), Alpha * 0.96f);
			const ColorRGBA C1 = AcAlpha(Mid, Alpha * 0.98f);
			const ColorRGBA C2 = AcAlpha(Tip, Alpha);
			AcQuad(pG, FeatherRoot + P * W0, FeatherRoot - P * W0, MidPoint - P * W1, MidPoint + P * W1, C0, C0, C1, C1);
			AcQuad(pG, MidPoint + P * W1, MidPoint - P * W1, TipPoint - P * W2, TipPoint + P * W2, C1, C1, C2, C2);

			// Narrow specular strip down the feather spine (volume, not glow).
			const ColorRGBA Hi = AcAlpha(AcMix(Mid, Tip, 0.65f), Alpha * 0.42f);
			const float HW = std::max(0.7f, W0 * 0.16f);
			AcQuadFlat(pG, FeatherRoot + P * HW, FeatherRoot - P * HW, MidPoint - P * (HW * 0.5f), MidPoint + P * (HW * 0.5f), Hi);
		}
	}

	// Wing bone: a bright ridge following the Bézier arm.
	for(int i = 0; i < 11; ++i)
	{
		const float U0 = i / 11.0f;
		const float U1 = (i + 1) / 11.0f;
		const vec2 A = AcBezier(Shoulder, P1, P2, P3, U0);
		const vec2 B = AcBezier(Shoulder, P1, P2, P3, U1);
		const float W = mix(3.2f, 1.0f, U0) * Scale;
		const ColorRGBA Bone = AcAlpha(AcMix(Root, Mid, 0.4f + U0 * 0.4f), Alpha * 0.85f);
		AcLine(pG, A, B, W, Bone);
	}

	}

void AcDrawWings(IGraphics *pG, vec2 Pos, int Item, float Scale, float Flap, float Time, float Alpha)
{
	if(Item <= 0)
		return;
	pG->TextureClear();
	pG->BlendNormal();
	pG->QuadsBegin();
	AcDrawWingSide(pG, Pos, -1, Item, Scale, Flap, Time, Alpha);
	AcDrawWingSide(pG, Pos, 1, Item, Scale, Flap, Time, Alpha);
	pG->QuadsEnd();
}

// --------------------------------------------------------------- glasses ---
void AcDrawGlasses(IGraphics *pG, vec2 Pos, vec2 Dir, int Item, float Scale, float Alpha)
{
	if(Item <= 0)
		return;
	const int Shape = (Item - 1) % 10;
	const ColorRGBA Frame = AcAlpha(AcColor(Item, 0.72f), Alpha);
	const ColorRGBA Lens = AcAlpha(AcColor(Item, 0.32f, 0.62f), Alpha * 0.72f);
	const ColorRGBA FrameShadow = AcAlpha(ColorRGBA(0.0f, 0.0f, 0.0f, 1.0f), Alpha * 0.34f);
	const ColorRGBA LensShine = AcAlpha(ColorRGBA(1.0f, 1.0f, 1.0f, 1.0f), Alpha * 0.26f);
	const ColorRGBA RimShine = AcAlpha(AcMix(Frame, ColorRGBA(1.0f, 1.0f, 1.0f, 1.0f), 0.55f), Alpha * 0.8f);
	const vec2 Center = Pos + vec2(Dir.x * 3.0f * Scale, -11.0f * Scale);
	const float Sep = 6.6f * Scale;
	const float R = 4.6f * Scale;

	pG->TextureClear();
	pG->BlendNormal();
	pG->QuadsBegin();

	if(Shape == 2) // single wide visor
	{
		AcQuadFlat(pG, Center + vec2(-13.0f, -3.5f) * Scale + vec2(0.0f, 1.2f) * Scale, Center + vec2(13.0f, -3.5f) * Scale + vec2(0.0f, 1.2f) * Scale, Center + vec2(12.0f, 4.0f) * Scale + vec2(0.0f, 1.2f) * Scale, Center + vec2(-12.0f, 4.0f) * Scale + vec2(0.0f, 1.2f) * Scale, FrameShadow);
		AcQuadFlat(pG, Center + vec2(-13.0f, -3.5f) * Scale, Center + vec2(13.0f, -3.5f) * Scale, Center + vec2(12.0f, 4.0f) * Scale, Center + vec2(-12.0f, 4.0f) * Scale, Frame);
		AcQuadFlat(pG, Center + vec2(-11.5f, -2.0f) * Scale, Center + vec2(11.5f, -2.0f) * Scale, Center + vec2(10.5f, 2.5f) * Scale, Center + vec2(-10.5f, 2.5f) * Scale, Lens);
		AcQuadFlat(pG, Center + vec2(-11.0f, -2.0f) * Scale, Center + vec2(11.0f, -2.0f) * Scale, Center + vec2(8.0f, -0.2f) * Scale, Center + vec2(-8.0f, -0.2f) * Scale, LensShine);
		AcLine(pG, Center + vec2(-11.0f, -3.0f) * Scale, Center + vec2(10.0f, -3.0f) * Scale, 0.9f * Scale, RimShine);
	}
	else
	{
		for(int Side = -1; Side <= 1; Side += 2)
		{
			if(Shape == 3 && Side < 0) // monocle: only one lens
				continue;
			const vec2 C = Center + vec2(Side * Sep, 0.0f);
			AcDot(pG, C + vec2(0.8f, 1.0f) * Scale, R * 1.22f, FrameShadow, 16);
			AcDot(pG, C, R * 1.22f, Frame, 16);
			AcDot(pG, C, R, Lens, 16);
			AcQuadFlat(pG, C + vec2(-R * 0.82f, -R * 0.40f), C + vec2(R * 0.82f, -R * 0.40f), C + vec2(R * 0.55f, R * 0.10f), C + vec2(-R * 0.55f, R * 0.10f), LensShine);
			AcLine(pG, C + vec2(-R * 0.82f, -R * 0.62f), C + vec2(R * 0.55f, -R * 0.86f), 0.8f * Scale, RimShine);
			AcLine(pG, C + vec2(Side * R * 1.05f, -R * 0.25f), C + vec2(Side * R * 2.6f, -R * 0.75f), 1.5f * Scale, FrameShadow);
			AcLine(pG, C + vec2(Side * R * 1.02f, -R * 0.34f), C + vec2(Side * R * 2.55f, -R * 0.84f), 1.0f * Scale, Frame);
			if(Shape == 0 || Shape == 6 || Shape == 7) // bright glint
				AcDot(pG, C + vec2(-R * 0.35f, -R * 0.35f), R * 0.28f, AcAlpha(ColorRGBA(1.0f, 1.0f, 1.0f, 1.0f), Alpha * 0.7f), 8);
			if(Shape == 1) // square frames
			{
				AcQuadFlat(pG, C + vec2(-R, -R) * 1.1f, C + vec2(R, -R) * 1.1f, C + vec2(R, R) * 1.1f, C + vec2(-R, R) * 1.1f, Frame);
				AcQuadFlat(pG, C + vec2(-R * 0.72f, -R * 0.72f), C + vec2(R * 0.72f, -R * 0.72f), C + vec2(R * 0.72f, R * 0.72f), C + vec2(-R * 0.72f, R * 0.72f), Lens);
			}
			if(Shape == 8) // cat-eye flick
				AcQuadFlat(pG, C + vec2(Side * R * 0.7f, R * 0.4f), C + vec2(Side * R * 2.0f, -R * 0.7f), C + vec2(Side * R * 1.7f, -R * 1.1f), C + vec2(Side * R * 0.6f, R * 0.0f), Frame);
			if(Shape == 9) // diamond
			{
				AcQuadFlat(pG, C + vec2(0.0f, -R * 1.35f), C + vec2(R * 1.15f, 0.0f), C + vec2(0.0f, R * 1.35f), C + vec2(-R * 1.15f, 0.0f), Frame);
				AcQuadFlat(pG, C + vec2(0.0f, -R * 0.9f), C + vec2(R * 0.78f, 0.0f), C + vec2(0.0f, R * 0.9f), C + vec2(-R * 0.78f, 0.0f), Lens);
			}
			if(Shape == 4) // heart lens
				AcDot(pG, C + vec2(0.0f, -R * 0.35f), R * 0.75f, AcAlpha(AcColor(Item, 0.45f), Alpha * 0.8f), 14);
			if(Shape == 5) // star spark
				AcDot(pG, C + vec2(R * 0.5f, -R * 0.5f), R * 0.28f, AcAlpha(ColorRGBA(1.0f, 0.95f, 0.6f, 1.0f), Alpha), 6);
		}
	}
	if(Shape != 2)
		AcLine(pG, Center + vec2(-Sep + R * 0.4f, -R * 0.2f), Center + vec2(Sep - R * 0.4f, -R * 0.2f), 1.2f * Scale, Frame);
	if(Shape == 3) // monocle chain
		AcLine(pG, Center + vec2(-Sep, R), Center + vec2(-Sep - 5.0f * Scale, 9.0f * Scale), 0.8f * Scale, Frame);
	pG->QuadsEnd();
}

// ------------------------------------------------------------------ hats ---
void AcDrawHat(IGraphics *pG, vec2 Pos, vec2 Dir, int Item, float Scale, float Alpha)
{
	if(Item <= 0)
		return;
	const int Shape = (Item - 1) % 10;
	const ColorRGBA Main = AcAlpha(AcColor(Item, 0.62f), Alpha);
	const ColorRGBA Dark = AcAlpha(AcColor(Item, 0.30f), Alpha);
	const ColorRGBA Light = AcAlpha(AcColor(Item, 0.85f), Alpha);
	const vec2 C = Pos + vec2(Dir.x * 2.0f * Scale, -24.0f * Scale);
	const ColorRGBA HatShadow = AcAlpha(ColorRGBA(0.0f, 0.0f, 0.0f, 1.0f), Alpha * 0.32f);

	pG->TextureClear();
	pG->BlendNormal();
	pG->QuadsBegin();

	if(Shape != 5)
	{
		AcQuadFlat(pG, C + vec2(-13.0f, 5.0f) * Scale, C + vec2(13.0f, 5.0f) * Scale, C + vec2(12.0f, 6.4f) * Scale, C + vec2(-12.0f, 6.4f) * Scale, HatShadow);
		AcLine(pG, C + vec2(-9.0f, 1.5f) * Scale, C + vec2(9.0f, 1.5f) * Scale, 1.1f * Scale, AcAlpha(Light, Alpha * 0.5f));
	}

	switch(Shape)
	{
	case 0: // crown
		AcQuadFlat(pG, C + vec2(-11.0f, 3.0f) * Scale, C + vec2(11.0f, 3.0f) * Scale, C + vec2(9.0f, -3.0f) * Scale, C + vec2(-9.0f, -3.0f) * Scale, Main);
		for(int i = -1; i <= 1; ++i)
			AcQuadFlat(pG, C + vec2(i * 7.0f - 2.0f, -3.0f) * Scale, C + vec2(i * 7.0f + 2.0f, -3.0f) * Scale, C + vec2(i * 7.0f + 1.4f, -11.0f) * Scale, C + vec2(i * 7.0f - 1.4f, -11.0f) * Scale, Light);
		AcDot(pG, C + vec2(0.0f, -4.0f) * Scale, 1.6f * Scale, ColorRGBA(1.0f, 0.84f, 0.25f, Alpha), 8);
		break;
	case 1: // cap
		AcQuadFlat(pG, C + vec2(-10.0f, 2.0f) * Scale, C + vec2(10.0f, 2.0f) * Scale, C + vec2(8.0f, -6.0f) * Scale, C + vec2(-7.0f, -6.0f) * Scale, Main);
		AcQuadFlat(pG, C + vec2(7.0f, 2.0f) * Scale, C + vec2(17.0f, 3.0f) * Scale, C + vec2(16.0f, 5.0f) * Scale, C + vec2(7.0f, 4.0f) * Scale, Dark);
		break;
	case 2: // top hat
		AcQuadFlat(pG, C + vec2(-14.0f, 4.0f) * Scale, C + vec2(14.0f, 4.0f) * Scale, C + vec2(13.0f, 1.0f) * Scale, C + vec2(-13.0f, 1.0f) * Scale, Dark);
		AcQuadFlat(pG, C + vec2(-8.0f, 1.0f) * Scale, C + vec2(8.0f, 1.0f) * Scale, C + vec2(7.0f, -15.0f) * Scale, C + vec2(-7.0f, -15.0f) * Scale, Main);
		AcQuadFlat(pG, C + vec2(-8.0f, -8.0f) * Scale, C + vec2(8.0f, -8.0f) * Scale, C + vec2(7.0f, -11.0f) * Scale, C + vec2(-7.0f, -11.0f) * Scale, Light);
		break;
	case 3: // wizard
		AcQuadFlat(pG, C + vec2(-12.0f, 3.0f) * Scale, C + vec2(12.0f, 3.0f) * Scale, C + vec2(9.0f, -2.0f) * Scale, C + vec2(-9.0f, -2.0f) * Scale, Dark);
		AcQuadFlat(pG, C + vec2(-9.0f, -2.0f) * Scale, C + vec2(8.0f, -2.0f) * Scale, C + vec2(4.0f, -20.0f) * Scale, C + vec2(-2.0f, -21.0f) * Scale, Main);
		AcDot(pG, C + vec2(5.0f, -18.0f) * Scale, 1.4f * Scale, ColorRGBA(1.0f, 0.9f, 0.5f, Alpha), 8);
		break;
	case 4: // cowboy
		AcQuadFlat(pG, C + vec2(-15.0f, 4.0f) * Scale, C + vec2(15.0f, 4.0f) * Scale, C + vec2(12.0f, 0.0f) * Scale, C + vec2(-12.0f, 0.0f) * Scale, Dark);
		AcQuadFlat(pG, C + vec2(-7.0f, 0.0f) * Scale, C + vec2(7.0f, 0.0f) * Scale, C + vec2(8.0f, -9.0f) * Scale, C + vec2(-8.0f, -9.0f) * Scale, Main);
		AcQuadFlat(pG, C + vec2(-6.0f, -8.0f) * Scale, C + vec2(6.0f, -8.0f) * Scale, C + vec2(6.0f, -10.0f) * Scale, C + vec2(-6.0f, -10.0f) * Scale, Light);
		break;
	case 5: // halo
	{
		const ColorRGBA Gold(1.0f, 0.86f, 0.36f, Alpha);
		for(int i = 0; i < 16; ++i)
		{
			const float A0 = i / 16.0f * 2.0f * pi;
			const float A1 = (i + 0.72f) / 16.0f * 2.0f * pi;
			AcLine(pG, C + vec2(cosf(A0), sinf(A0) * 0.34f) * 12.0f * Scale, C + vec2(cosf(A1), sinf(A1) * 0.34f) * 12.0f * Scale, 1.3f * Scale, Gold);
		}
		break;
	}
	case 6: // horns
		for(int Side = -1; Side <= 1; Side += 2)
			AcQuadFlat(pG, C + vec2(Side * 4.0f, 1.0f) * Scale, C + vec2(Side * 11.0f, -1.0f) * Scale, C + vec2(Side * 14.0f, -12.0f) * Scale, C + vec2(Side * 9.0f, -5.0f) * Scale, Main);
		break;
	case 7: // beanie
		AcQuadFlat(pG, C + vec2(-9.0f, 3.0f) * Scale, C + vec2(9.0f, 3.0f) * Scale, C + vec2(8.0f, -7.0f) * Scale, C + vec2(-8.0f, -7.0f) * Scale, Main);
		AcQuadFlat(pG, C + vec2(-10.0f, 2.0f) * Scale, C + vec2(10.0f, 2.0f) * Scale, C + vec2(10.0f, 4.0f) * Scale, C + vec2(-10.0f, 4.0f) * Scale, Dark);
		AcDot(pG, C + vec2(0.0f, -9.0f) * Scale, 2.6f * Scale, Light, 12);
		break;
	case 8: // propeller
		AcQuadFlat(pG, C + vec2(-8.0f, 2.0f) * Scale, C + vec2(8.0f, 2.0f) * Scale, C + vec2(7.0f, -6.0f) * Scale, C + vec2(-7.0f, -6.0f) * Scale, Main);
		AcLine(pG, C + vec2(0.0f, -4.0f) * Scale, C + vec2(0.0f, -11.0f) * Scale, 1.0f * Scale, Dark);
		AcLine(pG, C + vec2(-8.0f, -12.0f) * Scale, C + vec2(8.0f, -12.0f) * Scale, 1.4f * Scale, Light);
		AcDot(pG, C + vec2(0.0f, -12.0f) * Scale, 1.6f * Scale, Light, 8);
		break;
	default: // flower / bow
		for(int i = 0; i < 5; ++i)
		{
			const float A = i / 5.0f * 2.0f * pi;
			AcDot(pG, C + vec2(cosf(A), sinf(A)) * 6.0f * Scale, 4.2f * Scale, Main, 12);
		}
		AcDot(pG, C, 3.0f * Scale, ColorRGBA(1.0f, 0.88f, 0.34f, Alpha), 12);
		break;
	}
	pG->QuadsEnd();
}

// ------------------------------------------------------------------ tails ---
void AcDrawTail(IGraphics *pG, vec2 Pos, vec2 Dir, int Item, float Scale, float Time, vec2 Velocity, float Alpha)
{
	if(Item <= 0)
		return;
	const int Shape = (Item - 1) % 10;
	const ColorRGBA Root = AcAlpha(AcColor(Item, 0.34f), Alpha);
	const ColorRGBA TipC = AcAlpha(AcColor(Item, 0.82f), Alpha);
	const float Sway = sinf(Time * 2.2f + Item * 0.7f) * 0.30f + std::clamp(-Velocity.x / 1.5f, -0.45f, 0.45f);
	const vec2 Base = Pos + vec2(-Dir.x * 17.0f * Scale, 6.0f * Scale);
	vec2 Prev = Base;

	pG->TextureClear();
	pG->BlendNormal();
	pG->QuadsBegin();

	for(int i = 0; i < 9; ++i)
	{
		const float T = (i + 1) / 9.0f;
		const float Wave = sinf(T * 3.4f - Time * 2.0f) * (5.0f + Sway * 9.0f) * Scale;
		const vec2 P = Base + vec2(-T * 34.0f * Scale + Wave, T * 26.0f * Scale + Sway * T * 12.0f * Scale);
		const vec2 Segment = P - Prev;
		const vec2 Perp = AcPerp(normalize(Segment));
		const float Width = mix(5.2f, 1.0f, T) * Scale * (Shape == 4 ? 1.5f : 1.0f);
		const ColorRGBA C0 = AcAlpha(AcMix(Root, TipC, T * 0.6f), Alpha * 0.96f);
		const ColorRGBA C1 = AcAlpha(AcMix(Root, TipC, T * 0.9f), Alpha);
		const ColorRGBA TailShadow = AcAlpha(ColorRGBA(0.0f, 0.0f, 0.0f, 1.0f), Alpha * 0.30f);
		const float SW = Width + 1.1f * Scale;
		AcQuadFlat(pG, Prev + Perp * SW + vec2(0.0f, 1.0f) * Scale, Prev - Perp * SW + vec2(0.0f, 1.0f) * Scale, P - Perp * (SW * 0.8f) + vec2(0.0f, 1.0f) * Scale, P + Perp * (SW * 0.8f) + vec2(0.0f, 1.0f) * Scale, TailShadow);
		AcQuad(pG, Prev + Perp * Width, Prev - Perp * Width, P - Perp * (Width * 0.75f), P + Perp * (Width * 0.75f), C0, C0, C1, C1);
		const float HW = std::max(0.55f, Width * 0.18f);
		AcQuadFlat(pG, Prev + Perp * HW, Prev - Perp * HW, P - Perp * (HW * 0.7f), P + Perp * (HW * 0.7f), AcAlpha(AcMix(Root, TipC, 0.72f), Alpha * 0.55f));
		Prev = P;
	}

	// Tip decorations make the ten families instantly recognizable.
	switch(Shape)
	{
	case 1: // demon spade
		AcQuadFlat(pG, Prev + vec2(-6.0f, -6.0f) * Scale, Prev + vec2(6.0f, -6.0f) * Scale, Prev + vec2(4.0f, 7.0f) * Scale, Prev + vec2(-4.0f, 7.0f) * Scale, TipC);
		break;
	case 2: // fluffy pom
		AcDot(pG, Prev, 5.0f * Scale, TipC, 14);
		break;
	case 3: // fox brush
		AcDot(pG, Prev + vec2(-2.0f, 2.0f) * Scale, 5.5f * Scale, TipC, 14);
		AcDot(pG, Prev + vec2(-6.0f, 6.0f) * Scale, 3.4f * Scale, ColorRGBA(1.0f, 1.0f, 1.0f, Alpha), 12);
		break;
	case 5: // flame
		AcQuadFlat(pG, Prev + vec2(-4.0f, 2.0f) * Scale, Prev + vec2(4.0f, 2.0f) * Scale, Prev + vec2(1.5f, -13.0f) * Scale, Prev + vec2(-1.5f, -13.0f) * Scale, ColorRGBA(1.0f, 0.55f, 0.10f, Alpha));
		break;
	case 6: // ice crystal
		AcQuadFlat(pG, Prev + vec2(0.0f, -9.0f) * Scale, Prev + vec2(6.0f, 1.0f) * Scale, Prev + vec2(0.0f, 6.0f) * Scale, Prev + vec2(-6.0f, 1.0f) * Scale, ColorRGBA(0.8f, 0.95f, 1.0f, Alpha));
		break;
	case 8: // star
		AcDot(pG, Prev, 4.5f * Scale, ColorRGBA(1.0f, 0.88f, 0.36f, Alpha), 6);
		break;
	default:
		AcDot(pG, Prev, 3.2f * Scale, TipC, 12);
		break;
	}
	pG->QuadsEnd();
}

// ------------------------------------------------------------------ ears ---
void AcDrawEars(IGraphics *pG, vec2 Pos, vec2 Dir, int Item, float Scale, float Time, float Lean, float Alpha)
{
	if(Item <= 0)
		return;
	const int Shape = (Item - 1) % 10;
	const ColorRGBA Main = AcAlpha(AcColor(Item, 0.64f), Alpha);
	const ColorRGBA Dark = AcAlpha(AcColor(Item, 0.28f), Alpha);
	const ColorRGBA Light = AcAlpha(AcColor(Item, 0.88f), Alpha);
	const ColorRGBA Shadow = AcAlpha(ColorRGBA(0.0f, 0.0f, 0.0f, 1.0f), Alpha * 0.34f);
	const float Wiggle = sinf(Time * 3.1f + Shape * 0.6f) * 0.055f;
	const float Sway = std::clamp(Lean + Wiggle, -0.62f, 0.62f);

	pG->TextureClear();
	pG->BlendNormal();
	pG->QuadsBegin();

	for(int Side = -1; Side <= 1; Side += 2)
	{
		const vec2 Base = Pos + vec2(Side * 8.0f * Scale + Dir.x * 1.0f * Scale, -18.0f * Scale);
		const float Height = (Shape == 1 || Shape == 3 ? 22.0f : 13.0f) * Scale;
		const vec2 Bend = vec2(Side * (3.0f + Sway * 12.0f) * Scale, -Height);
		const vec2 Tip = Base + Bend;

		// contact shadow, then the shaded body of the ear
		AcQuadFlat(pG, Base + vec2(0.0f, 1.4f) * Scale + vec2(Side * 4.0f, 0.0f) * Scale, Base + vec2(0.0f, 1.4f) * Scale + vec2(Side * 10.0f, 0.0f) * Scale, Base + Bend * 0.62f + vec2(0.0f, 1.4f) * Scale + vec2(Side * 2.0f, 0.0f) * Scale, Base + Bend * 0.62f + vec2(0.0f, 1.4f) * Scale + vec2(Side * -2.0f, 0.0f) * Scale, Shadow);
		switch(Shape)
		{
		case 1: // long elf ear
		case 2: // fox
		case 4: // demon horn
			AcQuad(pG, Base + vec2(Side * -4.0f, 2.0f) * Scale, Base + vec2(Side * 6.0f, 1.0f) * Scale, Tip + vec2(Side * 2.0f, 0.0f) * Scale, Tip + vec2(Side * -1.0f, 2.0f) * Scale, Dark, Main, Light, Main);
			break;
		case 3: // bunny
		{
			const vec2 Mid = Base + Bend * 0.52f;
			AcQuad(pG, Base + vec2(Side * -4.2f, 0.0f) * Scale, Base + vec2(Side * 4.2f, 0.0f) * Scale, Mid + vec2(Side * 3.2f, 0.0f) * Scale, Mid + vec2(Side * -3.2f, 0.0f) * Scale, Dark, Main, Light, Main);
			AcQuad(pG, Mid + vec2(Side * -3.2f, 0.0f) * Scale, Mid + vec2(Side * 3.2f, 0.0f) * Scale, Tip + vec2(Side * 1.6f, 0.0f) * Scale, Tip + vec2(Side * -1.6f, 0.0f) * Scale, Main, Light, Light, Main);
			break;
		}
		case 5: // feather
			AcQuad(pG, Base + vec2(Side * -4.0f, 0.0f) * Scale, Base + vec2(Side * 4.0f, 0.0f) * Scale, Tip, Tip + vec2(Side * -2.0f, 0.0f) * Scale, Dark, Main, Light, Main);
			AcLine(pG, Base, Tip, 1.0f * Scale, AcAlpha(Light, Alpha * 0.7f));
			break;
		case 6: // bear
			AcDot(pG, Base + vec2(Side * 2.0f, -4.0f) * Scale + vec2(0.0f, 1.0f) * Scale, 5.2f * Scale, Shadow, 14);
			AcDot(pG, Base + vec2(Side * 2.0f, -4.0f) * Scale, 5.2f * Scale, Main, 14);
			AcDot(pG, Base + vec2(Side * 1.0f, -6.0f) * Scale, 2.6f * Scale, Light, 12);
			break;
		case 7: // antlers
			AcLine(pG, Base, Tip, 2.0f * Scale, Dark);
			AcLine(pG, Base + vec2(0.0f, 0.6f) * Scale, Tip, 1.2f * Scale, Main);
			AcLine(pG, Base + Bend * 0.55f, Base + Bend * 0.55f + vec2(Side * 8.0f, -5.0f) * Scale, 1.5f * Scale, Main);
			AcLine(pG, Base + Bend * 0.78f, Base + Bend * 0.78f + vec2(Side * -6.0f, -4.0f) * Scale, 1.2f * Scale, Light);
			break;
		case 8: // leaf
			AcQuad(pG, Base + vec2(Side * -5.0f, 0.0f) * Scale, Base + vec2(Side * 5.0f, 0.0f) * Scale, Tip + vec2(Side * 3.0f, -2.0f) * Scale, Tip + vec2(Side * -3.0f, -2.0f) * Scale, Dark, Main, Light, Main);
			AcLine(pG, Base, Tip, 0.9f * Scale, AcAlpha(Light, Alpha * 0.7f));
			break;
		case 9: // star
			AcDot(pG, Tip, 4.2f * Scale, Main, 6);
			AcDot(pG, Tip + vec2(-1.0f, -1.0f) * Scale, 2.0f * Scale, Light, 6);
			AcLine(pG, Base, Tip, 1.3f * Scale, Dark);
			break;
		default: // cat
			AcQuad(pG, Base + vec2(Side * -5.0f, 1.0f) * Scale, Base + vec2(Side * 5.0f, 1.0f) * Scale, Tip, Tip + vec2(Side * -1.5f, 2.0f) * Scale, Dark, Main, Light, Main);
			AcQuad(pG, Base + vec2(Side * -2.0f, 0.0f) * Scale, Base + vec2(Side * 1.5f, 0.0f) * Scale, Base + Bend * 0.62f + vec2(Side * 0.6f, 0.0f) * Scale, Base + Bend * 0.62f + vec2(Side * -1.0f, 0.0f) * Scale, AcAlpha(Light, Alpha * 0.72f), AcAlpha(Light, Alpha * 0.72f), AcAlpha(Main, Alpha * 0.72f), AcAlpha(Main, Alpha * 0.72f));
			break;
		}
	}
	pG->QuadsEnd();
}

// Item names shown in the editor and in the equipped list.
const char *AcItemName(int Category, int Item)
{
	static char aNames[5][AVATAR_ITEMS][32];
	if(Item <= 0)
		return BcLocalize("Пусто");
	const int Id = std::clamp(Item, 1, AVATAR_ITEMS) - 1;
	char *pBuf = aNames[Category][Id];
	const char *apFamilies[6] = {"Ангел", "Демон", "Фея", "Дракон", "Иней", "Радуга"};
	const char *apGlasses[10] = {"Круг", "Квадрат", "Визор", "Монокль", "Сердце", "Звезда", "Очки", "Гогглы", "Кошка", "Ромб"};
	const char *apHats[10] = {"Корона", "Кепка", "Цилиндр", "Колпак", "Ковбой", "Ореол", "Рога", "Шапка", "Пропеллер", "Цветок"};
	const char *apTails[10] = {"Перо", "Стрела", "Пух", "Лиса", "Грива", "Пламя", "Лёд", "Лента", "Звезда", "Кольцо"};
	const char *apWings[10] = {"Свет", "Угли", "Крылья", "Чешуя", "Пух", "Лёд", "Стекло", "Пламя", "Перо", "Радуга"};
	const char *apEars[10] = {"Кошка", "Эльф", "Лиса", "Кролик", "Рога", "Перо", "Медведь", "Олени", "Лист", "Звезда"};
	const char *apBase = "Очки";
	switch(Category)
	{
	case 0: apBase = apWings[Id / 5]; break;
	case 1: apBase = apGlasses[Id % 10]; break;
	case 2: apBase = apHats[Id % 10]; break;
	case 3: apBase = apTails[Id % 10]; break;
	case 4: apBase = apEars[Id % 10]; break;
	}
	if(Category == 0)
		str_format(pBuf, sizeof(aNames[0][0]), "%s · %s %d", apBase, apFamilies[Id / 5], Id % 5 + 1);
	else
		str_format(pBuf, sizeof(aNames[0][0]), "%s %d", apBase, Id + 1);
	return pBuf;
}

void AcDrawIcon(IGraphics *pG, int Category, int Item, vec2 Center, float Scale, float Alpha)
{
	ColorRGBA A = AcAlpha(AcColor(std::max(Item, 1), 0.52f), Alpha);
	ColorRGBA B = AcAlpha(AcColor(std::max(Item, 1), 0.86f), Alpha);
	pG->SetColor4(A, A, B, B);
	switch(Category)
	{
	case 0: // wings
		for(int Side = -1; Side <= 1; Side += 2)
		{
			AcQuadFlat(pG, Center + vec2(Side * 2.0f, 0.0f) * Scale, Center + vec2(Side * 15.0f, -5.0f) * Scale, Center + vec2(Side * 20.0f, 6.0f) * Scale, Center + vec2(Side * 4.0f, 4.0f) * Scale, A);
			AcQuadFlat(pG, Center + vec2(Side * 3.0f, 1.0f) * Scale, Center + vec2(Side * 13.0f, 2.0f) * Scale, Center + vec2(Side * 16.0f, 8.0f) * Scale, Center + vec2(Side * 5.0f, 6.0f) * Scale, B);
		}
		break;
	case 1: // glasses
		AcDot(pG, Center + vec2(-7.0f, 0.0f) * Scale, 5.0f * Scale, B, 12);
		AcDot(pG, Center + vec2(7.0f, 0.0f) * Scale, 5.0f * Scale, B, 12);
		AcDot(pG, Center + vec2(-7.0f, 0.0f) * Scale, 3.2f * Scale, A, 12);
		AcDot(pG, Center + vec2(7.0f, 0.0f) * Scale, 3.2f * Scale, A, 12);
		AcLine(pG, Center + vec2(-3.0f, 0.0f) * Scale, Center + vec2(3.0f, 0.0f) * Scale, 1.0f * Scale, B);
		break;
	case 2: // hat
		AcQuadFlat(pG, Center + vec2(-10.0f, 4.0f) * Scale, Center + vec2(10.0f, 4.0f) * Scale, Center + vec2(8.0f, -3.0f) * Scale, Center + vec2(-8.0f, -3.0f) * Scale, A);
		AcQuadFlat(pG, Center + vec2(-6.0f, -3.0f) * Scale, Center + vec2(6.0f, -3.0f) * Scale, Center + vec2(3.0f, -12.0f) * Scale, Center + vec2(-3.0f, -12.0f) * Scale, B);
		break;
	case 4: // ears
		for(int Side = -1; Side <= 1; Side += 2)
		{
			AcQuadFlat(pG, Center + vec2(Side * 3.0f, 5.0f) * Scale, Center + vec2(Side * 10.0f, 4.0f) * Scale, Center + vec2(Side * 9.0f, -9.0f) * Scale, Center + vec2(Side * 5.0f, -4.0f) * Scale, A);
			AcQuadFlat(pG, Center + vec2(Side * 4.5f, 3.0f) * Scale, Center + vec2(Side * 8.0f, 2.0f) * Scale, Center + vec2(Side * 7.5f, -5.5f) * Scale, Center + vec2(Side * 5.5f, -2.0f) * Scale, B);
		}
		break;
	default: // tail
	{
		vec2 Prev = Center + vec2(6.0f, -6.0f) * Scale;
		for(int i = 0; i < 5; ++i)
		{
			const float T = (i + 1) / 5.0f;
			const vec2 P = Center + vec2(6.0f - 20.0f * T, -6.0f + 14.0f * T + sinf(T * 3.0f) * 3.0f) * Scale;
			AcLine(pG, Prev, P, (5.0f - T * 3.0f) * Scale, i % 2 ? A : B);
			Prev = P;
		}
		break;
	}
	}
}

// --------------------------------------------------------------- state -----
struct SAvatarState
{
	float m_Time = 0.0f;
	float m_Flap = 0.0f;
	float m_FlapVel = 0.0f;
	float m_LastVy = 0.0f;
	bool m_WasAirborne = false;
	float m_TailLean = 0.0f;
	float m_TailLeanVel = 0.0f;
	float m_EarLean = 0.0f;
	float m_EarLeanVel = 0.0f;
};

SAvatarState s_aAvatar[MAX_CLIENTS];
SAvatarState s_Doll;
float s_MoodTimer = 0.0f;

int ActiveWing(int ClientId)
{
	(void)ClientId;
	if(g_Config.m_BcAvatarWing > 0)
		return g_Config.m_BcAvatarWing;
	if(g_Config.m_BcWings)
		return std::clamp(g_Config.m_BcWingsPreset * 5 + 1, 1, AVATAR_ITEMS);
	return 0;
}
} // namespace

// --------------------------------------------------- settings UI helpers ---
int BestClientAvatarItemCount(int Category)
{
	return Category == 0 ? AVATAR_ITEMS : 10;
}

const char *BestClientAvatarItemName(int Category, int Item)
{
	return AcItemName(Category, Item);
}

void BestClientDrawAvatarIcon(IGraphics *pGraphics, int Category, int Item, vec2 Center, float Scale, float Alpha)
{
	if(!pGraphics)
		return;
	pGraphics->TextureClear();
	pGraphics->BlendNormal();
	pGraphics->QuadsBegin();
	AcDrawIcon(pGraphics, Category, Item, Center, Scale, Alpha);
	pGraphics->QuadsEnd();
}

void BestClientRenderAvatarPreview(IGraphics *pGraphics, float Time, vec2 Center, float Scale)
{
	if(!pGraphics)
		return;
	const vec2 Facing(1.0f, 0.0f);
	const int Wing = ActiveWing(-1);
	AcDrawTail(pGraphics, Center, Facing, g_Config.m_BcAvatarTail, Scale * 0.95f, Time, vec2(0.0f, 0.0f), 1.0f);
	AcDrawWings(pGraphics, Center, Wing, Scale * 0.95f, sinf(Time * 3.2f) * 0.20f, Time, 1.0f);

	pGraphics->TextureClear();
	pGraphics->BlendNormal();
	pGraphics->QuadsBegin();
	AcDot(pGraphics, Center + vec2(0.0f, 2.0f) * Scale, 17.0f * Scale, ColorRGBA(0.28f, 0.17f, 0.10f, 0.55f), 24);
	AcDot(pGraphics, Center, 16.5f * Scale, ColorRGBA(0.94f, 0.75f, 0.48f, 1.0f), 24);
	AcDot(pGraphics, Center + vec2(-4.5f, -5.5f) * Scale, 5.0f * Scale, ColorRGBA(1.0f, 1.0f, 1.0f, 0.22f), 12);
	AcDot(pGraphics, Center + vec2(-6.5f, 1.5f) * Scale, 2.8f * Scale, ColorRGBA(1.0f, 0.45f, 0.45f, 0.42f), 12);
	AcDot(pGraphics, Center + vec2(6.5f, 1.5f) * Scale, 2.8f * Scale, ColorRGBA(1.0f, 0.45f, 0.45f, 0.42f), 12);
	AcDot(pGraphics, Center + vec2(-5.5f, -1.0f) * Scale, 2.0f * Scale, ColorRGBA(0.12f, 0.10f, 0.09f, 1.0f), 10);
	AcDot(pGraphics, Center + vec2(5.5f, -1.0f) * Scale, 2.0f * Scale, ColorRGBA(0.12f, 0.10f, 0.09f, 1.0f), 10);
	pGraphics->QuadsEnd();

	AcDrawEars(pGraphics, Center, Facing, g_Config.m_BcAvatarEars, Scale * 0.95f, Time, sinf(Time * 2.1f) * 0.14f, 1.0f);
	AcDrawGlasses(pGraphics, Center, Facing, g_Config.m_BcAvatarGlasses, Scale * 0.95f, 1.0f);
	AcDrawHat(pGraphics, Center, Facing, g_Config.m_BcAvatarHat, Scale * 0.95f, 1.0f);
	pGraphics->SetColor(1.0f, 1.0f, 1.0f, 1.0f);
}

// --------------------------------------------------------- in-game render ---
void BestClientRenderWings(IGraphics *pGraphics, CGameClient *pGameClient, int ClientId, vec2 Position, vec2 Velocity, vec2 Direction, float Alpha)
{
	(void)Direction;
	if(!pGraphics || !pGameClient || ClientId < 0 || ClientId >= MAX_CLIENTS)
		return;
	SAvatarState &State = s_aAvatar[ClientId];
	const float DeltaTime = std::clamp(pGameClient->Client()->RenderFrameTime(), 0.0f, 0.05f);
	State.m_Time += DeltaTime;
	if(!BcIsOwnTee(pGameClient, ClientId) || BcFxSuppressed(pGameClient))
		return;
	if(pGameClient->m_Snap.m_SpecInfo.m_Active)
		return;
	const int Wing = ActiveWing(ClientId);
	if(Wing <= 0)
		return;

	// Jump detection: a sharp upward velocity gives an impulse to the flap spring.
	const float Vy = Velocity.y;
	const bool Airborne = Vy < -3.0f;
	if(Airborne && !State.m_WasAirborne)
		State.m_FlapVel += 7.0f;
	State.m_WasAirborne = Airborne;

	const float Speed = std::clamp(length(Velocity) / 2.0f, 0.0f, 2.5f);
	const float Lift = std::clamp(-Vy / 3.0f, 0.0f, 1.4f); // rising = active flapping
	const float Power = std::clamp(g_Config.m_BcWingsPower / 100.0f, 0.0f, 1.0f);
	const float Frequency = 2.0f + Speed * 1.1f + Lift * 4.2f + Power * 1.4f;
	const float Amplitude = 0.18f + Power * 0.28f + Lift * 0.34f + Speed * 0.06f;
	const float Target = sinf(State.m_Time * Frequency) * Amplitude - Lift * 0.20f;

	// Stiff spring + damping keeps the wings moving after a jump or a direction change.
	State.m_FlapVel += (Target - State.m_Flap) * (58.0f + Lift * 30.0f) * DeltaTime;
	State.m_FlapVel *= 1.0f / (1.0f + 5.0f * DeltaTime);
	State.m_Flap += State.m_FlapVel * DeltaTime;
	State.m_Flap = std::clamp(State.m_Flap, -0.85f, 0.85f);
	State.m_LastVy = Vy;

	const float Scale = std::clamp(g_Config.m_BcWingsSize / 100.0f, 0.5f, 2.0f);
	AcDrawWings(pGraphics, Position, Wing, Scale, State.m_Flap, State.m_Time, Alpha);
}

void BestClientRenderAvatarAccessories(IGraphics *pGraphics, CGameClient *pGameClient, int ClientId, vec2 Position, vec2 Velocity, vec2 Direction, float Alpha)
{
	if(!pGraphics || !pGameClient || ClientId < 0 || ClientId >= MAX_CLIENTS)
		return;
	if(!g_Config.m_BcAvatarShowInGame || g_Config.m_BcAvatarTail <= 0 || Alpha <= 0.0f)
		return;
	if(!BcIsOwnTee(pGameClient, ClientId) || BcFxSuppressed(pGameClient))
		return;
	if(pGameClient->m_Snap.m_SpecInfo.m_Active)
		return;
	SAvatarState &State = s_aAvatar[ClientId];
	const float DeltaTime = std::clamp(pGameClient->Client()->RenderFrameTime(), 0.0f, 0.05f);
	const float TailTarget = std::clamp(-Velocity.x / 1.5f, -0.45f, 0.45f);
	State.m_TailLeanVel += (TailTarget - State.m_TailLean) * 42.0f * DeltaTime;
	State.m_TailLeanVel *= 1.0f / (1.0f + 6.0f * DeltaTime);
	State.m_TailLean += State.m_TailLeanVel * DeltaTime;
	AcDrawTail(pGraphics, Position, Direction, g_Config.m_BcAvatarTail, 1.0f, State.m_Time, vec2(-State.m_TailLean * 1.5f, Velocity.y), Alpha);
	pGraphics->SetColor(1.0f, 1.0f, 1.0f, 1.0f);
}

void BestClientRenderAvatarFace(IGraphics *pGraphics, CGameClient *pGameClient, int ClientId, vec2 Position, vec2 Velocity, vec2 Direction, float Alpha)
{
	(void)Velocity;
	if(!pGraphics || !pGameClient || ClientId < 0 || ClientId >= MAX_CLIENTS)
		return;
	if(!g_Config.m_BcAvatarShowInGame || Alpha <= 0.0f)
		return;
	if(g_Config.m_BcAvatarGlasses <= 0 && g_Config.m_BcAvatarHat <= 0 && g_Config.m_BcAvatarEars <= 0)
		return;
	if(!BcIsOwnTee(pGameClient, ClientId) || BcFxSuppressed(pGameClient))
		return;
	if(pGameClient->m_Snap.m_SpecInfo.m_Active)
		return;
	SAvatarState &State = s_aAvatar[ClientId];
	const float DeltaTime = std::clamp(pGameClient->Client()->RenderFrameTime(), 0.0f, 0.05f);
	const float EarTarget = std::clamp(-Velocity.x / 8.0f, -0.48f, 0.48f);
	State.m_EarLeanVel += (EarTarget - State.m_EarLean) * 46.0f * DeltaTime;
	State.m_EarLeanVel *= 1.0f / (1.0f + 7.0f * DeltaTime);
	State.m_EarLean += State.m_EarLeanVel * DeltaTime;
	AcDrawEars(pGraphics, Position, Direction, g_Config.m_BcAvatarEars, 1.0f, State.m_Time, State.m_EarLean, Alpha);
	AcDrawGlasses(pGraphics, Position, Direction, g_Config.m_BcAvatarGlasses, 1.0f, Alpha);
	AcDrawHat(pGraphics, Position, Direction, g_Config.m_BcAvatarHat, 1.0f, Alpha);
	pGraphics->SetColor(1.0f, 1.0f, 1.0f, 1.0f);
}

// --------------------------------------------------------------- editor ----
void CMenus::RenderSettingsBestClientAvatar(CUIRect MainView)
{
	const float DeltaTime = Client()->RenderFrameTime();
	s_Doll.m_Time += DeltaTime;
	s_MoodTimer = std::max(0.0f, s_MoodTimer - DeltaTime);

	CUIRect Root;
	if(BestClientUiTheme::IsNewTabOption())
	{
		Root = *Ui()->Screen();
		Root.y += 24.0f;
		Root.h -= 24.0f;
		Root.Draw(ColorRGBA(0.035f, 0.042f, 0.062f, 1.0f), IGraphics::CORNER_NONE, 0.0f);
		Root.Margin(12.0f, &Root);
	}
	else
	{
		Root = MainView;
	}

	// The editor is a full-screen page: swallow clicks so the settings behind it never react.
	static int s_AvatarBlockerId = 0;
	Ui()->DoButtonLogic(&s_AvatarBlockerId, 0, &Root, BUTTONFLAG_LEFT);

	CUIRect Header;
	Root.HSplitTop(42.0f, &Header, &Root);
	Header.Draw(ColorRGBA(0.055f, 0.062f, 0.09f, 0.98f), IGraphics::CORNER_ALL, 9.0f);
	CUIRect Back;
	Header.VSplitLeft(92.0f, &Back, &Header);
	Back.Margin(6.0f, &Back);
	static int s_BackId = 0;
	if(Ui()->DoButtonLogic(&s_BackId, 0, &Back, BUTTONFLAG_LEFT))
		SetBestClientSettingsTab(BESTCLIENT_TAB_INFO);
	Back.Draw(ColorRGBA(0.16f, 0.11f, 0.22f, 0.9f), IGraphics::CORNER_ALL, 6.0f);
	Ui()->DoLabel(&Back, "← Назад", 13.0f, TEXTALIGN_MC);
	Ui()->DoLabel(&Header, "ОБРАЗ · примерь на колобка", 20.0f, TEXTALIGN_ML);

	static const char *apCategories[] = {"Крылья", "Очки", "Шляпы", "Хвосты"};
	static int s_Category = 0;
	static int s_aCategoryIds[4] = {};
	static int s_aItemIds[4][AVATAR_ITEMS] = {};
	static int s_aUnequipIds[4] = {};
	static int s_DragItem = 0;
	static int s_DragCategory = 0;
	static vec2 s_DragStart;

	CUIRect Body;
	Root.HSplitTop(10.0f, nullptr, &Body);

	CUIRect DollPanel, ItemsPanel;
	Body.VSplitLeft(280.0f, &DollPanel, &ItemsPanel);
	DollPanel.Draw(ColorRGBA(0.075f, 0.055f, 0.11f, 0.98f), IGraphics::CORNER_ALL, 12.0f);
	ItemsPanel.Draw(ColorRGBA(0.05f, 0.055f, 0.08f, 0.98f), IGraphics::CORNER_ALL, 12.0f);

	// ---- category bar ----
	CUIRect CatBar, GridArea;
	ItemsPanel.Margin(12.0f, &ItemsPanel);
	ItemsPanel.HSplitTop(36.0f, &CatBar, &GridArea);
	for(int i = 0; i < 4; ++i)
	{
		CUIRect Btn;
		CatBar.VSplitLeft(112.0f, &Btn, &CatBar);
		Btn.Margin(2.0f, &Btn);
		const bool Active = s_Category == i;
		Btn.Draw(Active ? ColorRGBA(0.36f, 0.20f, 0.55f, 1.0f) : ColorRGBA(0.12f, 0.12f, 0.16f, 1.0f), IGraphics::CORNER_ALL, 6.0f);
		if(Ui()->DoButtonLogic(&s_aCategoryIds[i], 0, &Btn, BUTTONFLAG_LEFT))
		{
			s_Category = i;
			s_DragItem = 0;
		}
		Ui()->DoLabel(&Btn, apCategories[i], 14.0f, TEXTALIGN_MC);
	}

	// ---- kolobok preview ----
	CUIRect Doll;
	DollPanel.Margin(12.0f, &DollPanel);
	DollPanel.HSplitTop(30.0f, &Doll, &DollPanel);
	Ui()->DoLabel(&Doll, "КОЛОБОК", 15.0f, TEXTALIGN_MC);
	CUIRect DollStage;
	DollPanel.HSplitTop(230.0f, &DollStage, &DollPanel);
	DollStage.Draw(ColorRGBA(0.11f, 0.085f, 0.16f, 1.0f), IGraphics::CORNER_ALL, 10.0f);

	const vec2 DollPos(DollStage.x + DollStage.w * 0.5f, DollStage.y + DollStage.h * 0.56f);
	const float DollScale = 1.55f;

	// Each accessory has its own landing spot on the kolobok.
	CUIRect aDrop[4];
	aDrop[0] = DollStage; // wings: behind the body
	aDrop[1] = DollStage; // glasses: face
	aDrop[2] = DollStage; // hat: head
	aDrop[3] = DollStage; // tail: behind the body
	aDrop[0].x = DollPos.x - 120.0f; aDrop[0].y = DollPos.y - 90.0f; aDrop[0].w = 240.0f; aDrop[0].h = 130.0f;
	aDrop[1].x = DollPos.x - 48.0f; aDrop[1].y = DollPos.y - 38.0f; aDrop[1].w = 96.0f; aDrop[1].h = 56.0f;
	aDrop[2].x = DollPos.x - 62.0f; aDrop[2].y = DollStage.y + 12.0f; aDrop[2].w = 124.0f; aDrop[2].h = 62.0f;
	aDrop[3].x = DollPos.x - 120.0f; aDrop[3].y = DollPos.y + 8.0f; aDrop[3].w = 240.0f; aDrop[3].h = 100.0f;

	// Back accessories draw their own quad batches — never nest QuadsBegin/End.
	AcDrawWings(Graphics(), DollPos, g_Config.m_BcAvatarWing, DollScale, sinf(s_Doll.m_Time * 2.4f) * 0.22f, s_Doll.m_Time, 1.0f);
	AcDrawTail(Graphics(), DollPos, vec2(1.0f, 0.0f), g_Config.m_BcAvatarTail, DollScale, s_Doll.m_Time, vec2(0.0f, 0.0f), 1.0f);

	Graphics()->TextureClear();
	Graphics()->BlendNormal();
	Graphics()->QuadsBegin();
	// ground shadow
	Graphics()->SetColor(ColorRGBA(0.02f, 0.01f, 0.04f, 0.55f));
	Graphics()->DrawCircle(DollPos.x, DollPos.y + 62.0f, 42.0f, 32);
	// body
	Graphics()->SetColor(ColorRGBA(0.96f, 0.80f, 0.42f, 1.0f));
	Graphics()->DrawCircle(DollPos.x, DollPos.y, 44.0f, 40);
	Graphics()->SetColor(ColorRGBA(1.0f, 0.90f, 0.63f, 1.0f));
	Graphics()->DrawCircle(DollPos.x - 9.0f, DollPos.y - 10.0f, 18.0f, 24);
	// mood blush
	if(s_MoodTimer > 0.0f)
	{
		Graphics()->SetColor(ColorRGBA(1.0f, 0.45f, 0.55f, 0.55f * std::min(1.0f, s_MoodTimer)));
		Graphics()->DrawCircle(DollPos.x - 20.0f, DollPos.y + 7.0f, 6.0f, 12);
		Graphics()->DrawCircle(DollPos.x + 20.0f, DollPos.y + 7.0f, 6.0f, 12);
	}
	// eyes and smile
	const ColorRGBA Face(0.16f, 0.10f, 0.08f, 1.0f);
	AcDot(Graphics(), DollPos + vec2(-14.0f, -3.0f), 3.6f, Face, 12);
	AcDot(Graphics(), DollPos + vec2(14.0f, -3.0f), 3.6f, Face, 12);
	AcDot(Graphics(), DollPos + vec2(-14.0f, -4.0f), 1.2f, ColorRGBA(1.0f, 1.0f, 1.0f, 1.0f), 8);
	AcDot(Graphics(), DollPos + vec2(14.0f, -4.0f), 1.2f, ColorRGBA(1.0f, 1.0f, 1.0f, 1.0f), 8);
	for(int i = -4; i <= 4; ++i)
	{
		const float T = i / 4.0f;
		AcDot(Graphics(), DollPos + vec2(i * 3.2f, 13.0f - fabsf(T) * 5.0f), 1.5f, Face, 8);
	}
	Graphics()->QuadsEnd();

	if(s_DragItem > 0)
	{
		const CUIRect &Spot = aDrop[s_DragCategory];
		const bool Hover = Ui()->MouseHovered(&Spot);
		Spot.Draw(ColorRGBA(0.85f, 0.70f, 0.25f, Hover ? 0.30f : 0.12f), IGraphics::CORNER_ALL, 8.0f);
	}

	// glasses and hat go on top of the kolobok
	AcDrawGlasses(Graphics(), DollPos, vec2(1.0f, 0.0f), g_Config.m_BcAvatarGlasses, DollScale * 0.85f, 1.0f);
	AcDrawHat(Graphics(), DollPos, vec2(1.0f, 0.0f), g_Config.m_BcAvatarHat, DollScale, 1.0f);

	// floating hearts when the kolobok likes an item
	if(s_MoodTimer > 0.0f)
	{
		Graphics()->QuadsBegin();
		for(int i = 0; i < 6; ++i)
		{
			const float Age = 1.0f - s_MoodTimer / 1.4f + i * 0.11f;
			const float F = fmodf(Age, 1.0f);
			const vec2 P = DollPos + vec2(sinf(i * 2.7f + s_Doll.m_Time) * 42.0f, 30.0f - F * 90.0f + i * 4.0f);
			const float A = (1.0f - F) * 0.9f;
			const ColorRGBA Pink(1.0f, 0.42f, 0.62f, A);
			AcDot(Graphics(), P + vec2(-3.0f, -2.0f), 4.0f, Pink, 10);
			AcDot(Graphics(), P + vec2(3.0f, -2.0f), 4.0f, Pink, 10);
			AcQuadFlat(Graphics(), P + vec2(-6.0f, -2.0f), P + vec2(6.0f, -2.0f), P + vec2(0.0f, 7.0f), P + vec2(0.0f, 7.0f), Pink);
		}
		Graphics()->QuadsEnd();
		CUIRect MoodLabel = DollStage;
		MoodLabel.HSplitTop(24.0f, &MoodLabel, nullptr);
		Ui()->DoLabel(&MoodLabel, "ЕМУ НРАВИТСЯ!", 15.0f, TEXTALIGN_MC);
	}
	Graphics()->SetColor(1.0f, 1.0f, 1.0f, 1.0f);

	// ---- equipped slots ----
	int *apSlots[4] = {
		&g_Config.m_BcAvatarWing, &g_Config.m_BcAvatarGlasses, &g_Config.m_BcAvatarHat, &g_Config.m_BcAvatarTail};
	for(int i = 0; i < 4; ++i)
	{
		CUIRect Row;
		DollPanel.HSplitTop(24.0f, &Row, &DollPanel);
		Row.Draw(ColorRGBA(0.13f, 0.10f, 0.18f, 0.95f), IGraphics::CORNER_ALL, 5.0f);
		char aBuf[64];
		str_format(aBuf, sizeof(aBuf), "%s: %s", apCategories[i], AcItemName(i, *apSlots[i]));
		Ui()->DoLabel(&Row, aBuf, 12.0f, TEXTALIGN_ML);
		CUIRect Clear;
		Row.VSplitRight(30.0f, &Row, &Clear);
		if(Ui()->DoButtonLogic(&s_aUnequipIds[i], 0, &Clear, BUTTONFLAG_LEFT))
		{
			*apSlots[i] = 0;
			s_MoodTimer = 0.0f;
		}
		Ui()->DoLabel(&Clear, "×", 14.0f, TEXTALIGN_MC);
	}

	// ---- item grid ----
	CUIRect ScrollHint;
	GridArea.HSplitTop(24.0f, &ScrollHint, &GridArea);
	char aHint[128];
	str_format(aHint, sizeof(aHint), "ЛКМ: взять и надеть на колобка · %d предметов · %s", AVATAR_ITEMS, apCategories[s_Category]);
	Ui()->DoLabel(&ScrollHint, aHint, 12.0f, TEXTALIGN_ML);

	const int Columns = 8;
	const float Gap = 4.0f;
	const float CellW = (GridArea.w - Gap * (Columns - 1)) / Columns;
	const float CellH = 40.0f;
	for(int i = 0; i < AVATAR_ITEMS; ++i)
	{
		const int Col = i % Columns;
		const int Row = i / Columns;
		CUIRect Cell;
		Cell.x = GridArea.x + Col * (CellW + Gap);
		Cell.y = GridArea.y + Row * (CellH + Gap);
		Cell.w = CellW;
		Cell.h = CellH;
		if(Cell.y + Cell.h > GridArea.y + GridArea.h)
			break;

		const bool Equipped = *apSlots[s_Category] == i + 1;
		Cell.Draw(Equipped ? ColorRGBA(0.34f, 0.24f, 0.10f, 1.0f) : ColorRGBA(0.10f, 0.11f, 0.15f, 1.0f), IGraphics::CORNER_ALL, 5.0f);
		if(s_DragItem == i + 1 && s_DragCategory == s_Category)
			Cell.Draw(ColorRGBA(0.55f, 0.35f, 0.75f, 0.45f), IGraphics::CORNER_ALL, 5.0f);

		CUIRect Icon;
		Cell.VSplitLeft(34.0f, &Icon, &Cell);
		Graphics()->TextureClear();
		Graphics()->BlendNormal();
		Graphics()->QuadsBegin();
		AcDrawIcon(Graphics(), s_Category, i + 1, vec2(Icon.x + Icon.w * 0.5f, Icon.y + Icon.h * 0.5f), 0.75f, 1.0f);
		Graphics()->QuadsEnd();

		char aName[48];
		str_format(aName, sizeof(aName), "%d. %s", i + 1, AcItemName(s_Category, i + 1));
		Ui()->DoLabel(&Cell, aName, 10.5f, TEXTALIGN_ML);

		// Manual drag tracking: press starts the drag, release on the doll equips it.
		if(Ui()->MouseButtonClicked(0) && Ui()->MouseHovered(&Cell))
		{
			s_DragItem = i + 1;
			s_DragCategory = s_Category;
			s_DragStart = Ui()->MousePos();
		}
		Ui()->DoButtonLogic(&s_aItemIds[s_Category][i], 0, &Cell, BUTTONFLAG_LEFT);
	}
	Graphics()->SetColor(1.0f, 1.0f, 1.0f, 1.0f);

	if(s_DragItem > 0 && !Ui()->MouseButton(0))
	{
		const bool OnSpot = Ui()->MouseHovered(&aDrop[s_DragCategory]);
		const bool WasClick = distance(Ui()->MousePos(), s_DragStart) < 8.0f;
		if(OnSpot || WasClick)
		{
			*apSlots[s_DragCategory] = s_DragItem;
			s_MoodTimer = 1.4f;
		}
		s_DragItem = 0;
	}

	// dragging preview follows the cursor
	if(s_DragItem > 0)
	{
		Graphics()->TextureClear();
		Graphics()->BlendNormal();
		Graphics()->QuadsBegin();
		AcDrawIcon(Graphics(), s_DragCategory, s_DragItem, Ui()->MousePos(), 1.0f, 0.85f);
		Graphics()->QuadsEnd();
		Graphics()->SetColor(1.0f, 1.0f, 1.0f, 1.0f);
	}
}
