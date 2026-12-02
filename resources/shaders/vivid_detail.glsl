//!DESC SourceMediaPlayer Vivid Detail
//!HOOK MAIN
//!BIND HOOKED

vec4 hook()
{
    vec4 center = HOOKED_tex(HOOKED_pos);
    vec3 n = HOOKED_texOff(vec2(0.0, -1.0)).rgb;
    vec3 s = HOOKED_texOff(vec2(0.0,  1.0)).rgb;
    vec3 w = HOOKED_texOff(vec2(-1.0, 0.0)).rgb;
    vec3 e = HOOKED_texOff(vec2( 1.0, 0.0)).rgb;

    vec3 minN = min(center.rgb, min(min(n, s), min(w, e)));
    vec3 maxN = max(center.rgb, max(max(n, s), max(w, e)));
    vec3 blur = (n + s + w + e) * 0.25;
    vec3 sharpened = clamp(center.rgb + (center.rgb - blur) * 0.55, minN, maxN);

    // Subtle saturation & micro-contrast polish
    float luma = dot(sharpened, vec3(0.2126, 0.7152, 0.0722));
    vec3 vivid = mix(vec3(luma), sharpened, 1.08);
    vivid = clamp((vivid - 0.5) * 1.04 + 0.5, 0.0, 1.0);
    return vec4(vivid, center.a);
}
