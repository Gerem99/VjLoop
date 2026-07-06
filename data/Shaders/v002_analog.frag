uniform sampler2DRect tex0;
uniform sampler2DRect tex1;
uniform vec2 texdim0;
uniform float barsamount;
uniform float distortion;
uniform int resolution;
uniform float vsync;
uniform float hsync;
varying vec3 pos;

void main (void)
{
    vec2 texCoord = vec2(pos.x, pos.y);
    
    // Apply vertical sync roll
    float vsy = mod(vsync * texdim0.y, texdim0.y);
    float tcY = mod(texCoord.y + vsy, texdim0.y);
    
    // Sample noise texture for distortion waves
    vec2 noiseCoord = vec2(texCoord.x, mod(tcY * float(resolution), texdim0.y));
    vec4 noiseCol = texture2DRect(tex1, noiseCoord);
    
    // Apply horizontal sync roll
    float hsy = mod(hsync * texdim0.x, texdim0.x);
    
    // Calculate horizontal distortion using sine wave and noise values
    float wave = sin(tcY * 0.05 + vsync) * distortion * 50.0;
    float noiseShift = (noiseCol.r - 0.5) * distortion * 100.0;
    float tcX = mod(texCoord.x + hsy + wave + noiseShift, texdim0.x);
    
    // Sample the input texture
    vec4 color = texture2DRect(tex0, vec2(tcX, tcY));
    
    // Add analog static/noise bars
    float barStatic = noiseCol.g * barsamount * 0.5;
    color.rgb += vec3(barStatic);
    
    gl_FragColor = color;
}
