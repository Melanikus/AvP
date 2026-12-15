// underwaterTone.psh.glsl: shaders/underwaterTone.psh in GLSL, the look under AvPx's water with the water's colour from the place (3dc/render_gl_underwater.cpp). Written
// 2026-12-15 for the AvP port. The HLSL file says the same maths and says what every number is; this is it word for word, with the registers as names. With no place counted
// (ToneMix.x and ToneMix.y both 0) it is the plain look of shaders/underwater.psh to the number, so OpenGL has this one only.
//
// WHICH WAY IS UP. The pictures are the card's own: the frame's copy and the place's tone are drawn into, and their first row is the BOTTOM (render_gl_targets.h). Screen here is
// Direct3D's, 0, 0 at the top left, because the line's depths (Under) are spread down it; the pictures are read at Down(Screen), 1 less its v.
//
// The pictures: Tex3 is the frame's copy, Tex4 the distance picture (Direct3D's SceneDepth: the surface pictures' first output, R32F, the card's own too, so read at Down(Screen); a frame with
// none gets a stand-in that is never used, as Edge.x is not below 0 then), Tex5 the place's tone.

in vec2 vTexture0;

out vec4 Color;

uniform sampler2D Tex3;   // Scene
uniform sampler2D Tex4;   // SceneDepth
uniform sampler2D Tex5;   // Place

uniform vec4 Under;         // how far below the water each corner of this strip is: x top left, y top right, z bottom left, w bottom right
uniform vec4 Look;          // x: how soft the line's edge is; y: how much of the look is shown, 0 to 1; z: how far the wobble moves the picture; w: the wobble's time, in turns
uniform vec4 Murk;          // red, green, blue: the water's fixed colour; w: how far one sees in it, in the game's units
uniform vec4 Edge;          // x: how far away the things in this draw are (less than 0: read each pixel's); y: how bright the line is; z: how wide; w: wobbles across the screen
uniform vec4 Strip;         // x: where this strip starts across the screen, 0 to 1; y: how many strips fit across it
uniform vec4 ToneMix;       // x: 1 when what is behind the water counts; y: 1 when the water's own picture counts; z: how much of the fixed colour is added; w: how much of the tone far things fade into
uniform vec4 PictureTone;   // red, green, blue: the water's own picture's average colour; w: how bright it is under the place's light

const float kTurn = 6.28318530718;
const float kHueBrightness = 0.75;   // what is seen under the water is multiplied by the tone's hue at this brightness

// Direct3D's place on a picture (v down) as the card's own picture has it (v up)
vec2 Down(vec2 at)
{
	return vec2(at.x, 1.0 - at.y);
}

void main()
{
	vec2 Screen = vTexture0;

	// how far below the water this pixel is, from its strip's four corners'
	float across = clamp((Screen.x - Strip.x) * Strip.y, 0.0, 1.0);
	float top = mix(Under.x, Under.y, across);
	float bottom = mix(Under.z, Under.w, across);
	float under = mix(top, bottom, Screen.y);

	// 0 above the line, 1 below it, with a soft edge a few pixels wide; times how much of the look is shown
	float below = clamp(under / Look.x + 0.5, 0.0, 1.0) * Look.y;

	// the frame as it was, and read a little to the side for the water
	vec3 clear = texture(Tex3, Down(Screen)).rgb;
	vec2 wobble = Look.z * vec2(sin((Screen.y * Edge.w + Look.w) * kTurn), cos((Screen.x * Edge.w + Look.w * 0.7) * kTurn));
	vec3 wet = texture(Tex3, Down(Screen + wobble)).rgb;

	// how far away the thing seen here is: from the depth picture (0 or less there is nothing drawn, and 1 is its empty value: far), or this draw's own distance when there is
	// no picture or the pixel is the gun's
	float seen = texture(Tex4, Down(Screen)).r;
	float farAway = Murk.w * 4.0;
	float picture = seen > 1.0 ? seen : farAway;
	float howFar = Edge.x < 0.0 ? picture : Edge.x;

	// THE TONE: what is behind the water as lit, and the water's own picture lit by the place's brightness, averaged (those that count), with the tint added on top; with
	// neither, the fixed colour. Its hue tints what is seen, and it is what far things fade into
	vec3 place = texture(Tex5, Down(Screen)).rgb;
	float counted = ToneMix.x + ToneMix.y;
	vec3 lit = PictureTone.rgb * dot(place, vec3(0.299, 0.587, 0.114)) * PictureTone.w;
	vec3 tone = (place * ToneMix.x + lit * ToneMix.y) / max(counted, 1.0) + Murk.rgb * ToneMix.z;
	vec3 hue = tone / max(max(tone.r, tone.g), max(tone.b, 0.001)) * kHueBrightness;
	vec3 seenTint = counted > 0.0 ? hue : Murk.rgb;
	vec3 farColour = (counted > 0.0 ? tone : Murk.rgb) * ToneMix.w;

	// the murk: 0 right at the eye, nearly all the water's colour past how far one sees
	float murk = 1.0 - exp(-howFar / Murk.w);
	wet = mix(wet * seenTint, farColour, murk);

	// the line on the water's edge: brightest where under is 0, none past its width either way
	float edge = clamp(1.0 - abs(under) / Edge.z, 0.0, 1.0) * Edge.y * Look.y;

	Color = AlphaTested(vec4(mix(clear, wet, below) + vec3(edge), 1.0));
}
