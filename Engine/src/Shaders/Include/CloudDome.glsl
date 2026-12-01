// 360: bulut kubbesi. Bulutlar ekran uzayında değil yön uzayında (boylam x yükseklik açısı) biriktirilir: kamera dönerken, nişan alırken,
// geri teperken geçmiş yeniden örneklenmez ve kırpılmaz; aynı yöne bakınca bulut hep aynıdır (gökyüzü sonsuzda, bulutlar kameranın yatay
// konumuna bağlı değil). Satırlar ufka yakın sıklaşır (ufka yakın bulutlar ekranda dikeyde sıkışır): yükseklik = min + aralık x (0.3 t + 0.7 t²)
const float kCloudDomeMinElev = -0.035;
const float kCloudDomeRange = 1.5707963 + 0.035;

vec3 CloudDomeDir(vec2 uv)
{
    float phi = (uv.x - 0.5) * 6.2831853;
    float t = uv.y;
    float elev = kCloudDomeMinElev + kCloudDomeRange * (0.3 * t + 0.7 * t * t);
    float c = cos(elev);
    return vec3(sin(phi) * c, sin(elev), -cos(phi) * c);
}

vec2 CloudDomeUV(vec3 d)
{
    float phi = atan(d.x, -d.z);
    float elev = asin(clamp(d.y, -1.0, 1.0));
    float s = clamp((elev - kCloudDomeMinElev) / kCloudDomeRange, 0.0, 1.0);
    float t = (-0.3 + sqrt(0.09 + 2.8 * s)) / 1.4;
    return vec2(phi / 6.2831853 + 0.5, t);
}
