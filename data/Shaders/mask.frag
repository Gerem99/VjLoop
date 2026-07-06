uniform sampler2DRect texClean;
uniform sampler2DRect texGlitched;
uniform sampler2DRect texMask;
uniform vec2 maskScale;
uniform int maskMotionOnly;
varying vec3 pos;

void main (void)
{
    vec2 texCoord = vec2(pos.x, pos.y);
    vec4 cleanCol = texture2DRect(texClean, texCoord);
    vec4 glitchedCol = texture2DRect(texGlitched, texCoord);
    
    // Scale coordinate to fit 160x120 mask
    vec2 maskCoord = texCoord * maskScale;
    vec4 maskCol = texture2DRect(texMask, maskCoord);
    
    float maskVal = maskCol.r;
    
    if (maskMotionOnly == 0) {
        maskVal = 1.0 - maskVal;
    }
    
    gl_FragColor = mix(cleanCol, glitchedCol, maskVal);
}
