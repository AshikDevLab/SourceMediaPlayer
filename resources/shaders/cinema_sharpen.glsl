//!DESC SourceMediaPlayer Cinema Crisp Sharpen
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
    vec3 detail = center.rgb - blur;

    // Anti-ringing clamp to local neighborhood contrast
    vec3 sharpened = clamp(center.rgb + detail * 0.42, minN, maxN);
    return vec4(sharpened, center.a);
}
