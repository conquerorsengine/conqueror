#pragma once

#include <algorithm>
#include <cmath>
#include "Core/Base/Base.h"
#include "RHI/Framebuffer.h"
#include "RHI/Shader.h"
#include "RHI/VertexArray.h"
#include "Renderer/RenderSettings.h"
#include "Scene/Scene.h"

#include <memory>
#include <vector>

namespace Conqueror { class FSR2Upscaler; class DLSSUpscaler; class XeSSUpscaler; class MetalFXUpscaler; }

namespace Conqueror
{
    class ExactDepth;
    struct RenderCamera;

    // Bir görünümün (editör viewport'u, oyun paneli, runtime pencere) HDR
    // render hedefleri ve post-process zinciri. Her görünüm kendi örneğine
    // sahiptir; böylece farklı boyutlu paneller birbirinin hedeflerini her
    // karede yeniden oluşturmaz.
    class CQ_API PostProcessStack
    {
    public:
        PostProcessStack();   // tanımı PostProcess.cpp'de (FSR2Upscaler eksik tür)
        ~PostProcessStack();
        PostProcessStack(const PostProcessStack&) = delete;
        PostProcessStack& operator=(const PostProcessStack&) = delete;

        // HDR sahne hedefini bağlar (RGBA16F + derinlik, MSAA kalite ayarından)
        void BeginScene(uint32_t width, uint32_t height);
        // Pixel Perfect Camera (Upscale Render Texture): son geçişte en yakın komşu örnekleme, AA kapalı
        void SetPointUpscale(bool on) { m_PointUpscale = on; }
        void EndScene();

        // Tüm zinciri çalıştırıp sonucu ŞU AN bağlı framebuffer'a yazar.
        // litScene: sahnede aydınlatılan 3D içerik var (Scene::HasRenderable3D); saf 2D'de nötr ton eşleme renkleri korur
        void Render(const PostProcessSettings& settings, const RenderCamera& camera, float time, bool litScene = true);
        // 317: editörün Ambient Occlusion görünümü: diğer efektler kapalıyken de SSAO hesaplanır ve görüntüyle (malzeme AO'su) ham
        // olarak çarpılır (ton eşleme / pozlama yok), Unreal'ın AO görselleştirmesi ve Unity HDRP'nin SSAO hata ayıklama görünümü gibi
        void SetAmbientOcclusionView(bool on) { m_AOView = on; }
        // 363: editor debug views (Ambient Occlusion, Lighting Only, Normals, ...) turn the effects off (settings.Enabled false) but keep the
        // project's anti-aliasing and upscaler: anti-aliasing only smooths edges and does not change what a view shows. With FXAA in their place
        // the thin gaps between the cubes flickered in the Ambient Occlusion view while moving the camera
        void SetDebugViewAntiAliasing(bool on) { m_DebugViewAA = on; }

        void ApplyHaloFlare(const glm::vec2& lightScreenPos, const glm::vec3& lightColor,
                            bool lightVisible, bool haloEnabled, std::shared_ptr<class Texture2D> haloTexture,
                            float haloStrength, bool flareEnabled, float flareStrength,
                            const std::vector<struct Scene::FlareElement>& flareElements);

        uint32_t GetSceneColorTexture() const;
        uint32_t GetSceneDepthTexture() const;
        // Bu karenin nesne hareket vektörleri (x >= 5000: hız yok; w: 1 hareket eden nesne, 2 nesnenin önceki karedeki yeri, 3 yeni beliren
        // sprite); bu kare çizilmediyse (hareket eden / silinen nesne yok, zamansal yöntem değil) 0. Viewport ızgarasının örtme payı geçmişi
        // nesnenin ayrıldığı yerde kullanılmaz (291 / 292)
        uint32_t GetObjectVelocityTexture() const { return m_FinalHasVelocity ? m_Velocity.Texture : 0; }
        // Sahne derinliğini başka bir çerçeve tamponunun derinlik ekine kopyalar (boyut farklıysa en yakın örnek; 274: Viewport'ta son
        // görüntünün üstüne çizilen Screen UI nesnelerin arkasında kalsın)
        void CopySceneDepthTo(uint32_t framebuffer, uint32_t width, uint32_t height) const;
        uint32_t GetAOTexture() const { return m_AOBlur.Texture; }
        uint32_t GetBloomTexture() const { return m_BloomMips.empty() ? 0 : m_BloomMips[0].Texture; }
        uint32_t GetWidth() const { return m_Width; }
        uint32_t GetHeight() const { return m_Height; }
        // Bu karede uygulanan kenar yumuşatma yöntemi ve yükseltici (seçilen yöntem bu sistemde yoksa en yakın karşılığı) ve iç
        // çözünürlük çarpanı (SSAA > 1, yükseltici < 1)
        AntiAliasingMode GetAppliedAntiAliasing() const { return m_AAMode; }
        UpscalerMode GetAppliedUpscaler() const { return m_Upscaler; }
        float GetRenderScale() const { return m_RenderScale; }
        std::shared_ptr<Framebuffer> GetSceneFramebuffer() const { return m_SceneFramebuffer; }

        // Eski API uyumluluğu (yalnızca AA; ton eşleme yok)
        void ApplyFXAA();
        void ApplySMAA();
        void ResetHistory() { m_HistoryValid = false; m_HasPrevViewProj = false; }
        // Bütün zamansal geçmişler (TAA, TAAU, FSR 2, SMAA T2x, kararlılık, GI, bulutlar) yeniden başlar: görüntünün bir kısmı birden
        // değişti (editörde ızgara / gizmo kapatıldı) ya da görünüm bir süre çizilmedi
        void ResetTemporalHistory();
        // Hata ayıklama görünümü (oyunda F1 tel kafes / F2 ışıksız / F4 yalnız ışık, 275): TAA geçmişi, önceki karenin matrisi ve derinliği,
        // otomatik pozlama ve ekran uzayı GI geçmişi son ışıklı karedeki halinde donar (TAA ve titreşim kapalı). F3'e dönünce görüntü
        // oturmuş haliyle anında gelir: eski mod yeni moda karışıp saydam sönmez, sıfırlanan geçmiş de saniyelerce yeniden yakınsamaz.
        // Kamera bu arada çok oynadıysa kamera kesmesi denetimi geçmişi sıfırlar. Dondurulamayan zamansal yükselticiler (TAAU, FSR 2,
        // DLSS, XeSS, MetalFX, SGSR 2, SMAA T2x, kararlılık) giriş ve çıkışta yeniden başlar
        void SetHoldTemporalHistory(bool hold);
        // Zamansal geçmişi ısıtma (339 / 328): bu karede bir zamansal yöntemin (TAA, TAAU, FSR 2, DLSS, XeSS, MetalFX, SGSR 2,
        // SMAA T2x, kararlılık) geçmişi baştan başladıysa (görünüm ilk kez ya da bir süre sonra yeniden çiziliyor: Play / Stop, sekme
        // değişimi; yöntem, çözünürlük ya da görünüm seçeneği değişti; kamera kesmesi) geçmiş tek örnekten başlar ve ilk karelerde her
        // titreşim konumu görüntüyü büyük ölçüde değiştirir: iç çözünürlük pikselinden ince ayrıntı (küplerin arası) ~10 kare yanıp söner.
        // Görünüm aynı sahne durumunu (zaman ilerlemeden, yalnız çizim) döndürülen sayı kadar daha çizerse her çizim titreşim dizisinin
        // sonraki konumunu biriktirir ve görüntü ilk karede oturmuş olarak gelir (bir kerelik ek çizim süresi). Döndürülen sayı titreşim
        // döngüsünün kalanı (yerel TAA 15, %67 TAAU / FSR 2 17); gerekmezse 0. cameraCut: sebep kamera kesmesi (oyun sırasında
        // ışınlanma: oyunda takılma olmasın diye çağıran atlayabilir). Bayrak okununca temizlenir
        // sizeOnly: yeniden başlama yalnız görünümün boyutu değiştiği için (Maximize On Play, panel boyutu): görünüm ısınmayı sonraki karelere
        // yayabilir (386: bir karede 8-16 yeniden çizim büyütmede donma yapıyordu)
        uint32_t TakeTemporalWarmup(bool* cameraCut = nullptr, bool* sizeOnly = nullptr);
        // r.RebuildSync: sahne hedefleri yeniden kurulduktan sonraki ilk çizimlerde GPU'nun bitirmesi beklenir (EndScene; AMD Polaris önlemi)
        static void SetRebuildSync(bool on);
        static bool GetRebuildSync();
        // r.CloudDome: hacimsel bulutlar yön uzayındaki kubbede birikir (360; 0: eski ekran uzayı yol)
        static void SetCloudDome(bool on);
        static bool GetCloudDome();
        // 291: düzenleyicide kamera dururken bir nesne silinip / gizlenip arkası açıldıysa (objectsVanished, Renderer3D::HasVanishedObjects) aynı
        // karede çizilecek titreşim döngüsünün kalanı: açılan alan ilk karede tek titreşimli düşük çözünürlüklü örnekten oluşuyor, sekiz karede
        // oturuyordu (silinen küpün arkasında duvarın üst kenarı ve karo çizgileri birkaç kare merdivenli / bulanık). Yalnız kamera dururken ve
        // titreşimli zamansal yöntemde; oyunda çağrılmaz (mermi izi gibi sürekli beliren / kaybolan nesneler takılmaya yol açardı)
        uint32_t TakeDisocclusionWarmup(bool objectsVanished);
        uint32_t WarmupPhases() const;   // etkin zamansal yöntemin titreşim döngüsünün bu kare dışındaki evre sayısı
        uint32_t m_DisocclusionCalls = 0, m_LastDisocclusionWarmup = 0xFFFF0000u;
        uint32_t m_EditRestartLeft = 0, m_EditRestartIndex = 0;   // 368: native TAA frames left in an edit warm-up's re-accumulation

        // Renderer3D: şu an bu görünümün sahne hedefine çiziliyorsa Temporal AA alt piksel titreşimi (NDC)
        static bool GetCurrentJitter(glm::vec2& outNDC);
        // Görüş-izdüşüm matrisine bu karenin TAA alt piksel titreşimini uygular (yalnız sahne hedefine çizilirken; değilse dokunmaz).
        // 2D dünya çizimi (sprite, metin, dünya canvas'ı) 3D sahneyle aynı titreşimle çizilmeli: titreşimsiz çizilen sprite'ın kenarları her
        // karede aynı piksellere düşüyor, TAA onları yumuşatamıyor, eğik kenarlar merdivenli kalıyordu
        static void ApplyCurrentJitter(glm::mat4& viewProjection);
        // Bu görünüm bu karede hareket verisi istiyor mu (nesne hareket vektörleri, hareket bayrağı, önceki konum): zamansal
        // yöntemler ve tek kare yöntemlerindeki zamansal kararlılık katmanı. Titreşim yalnız GetCurrentJitter ile uygulanır
        static bool WantsMotionData();
        // Şu an bu görünümün sahne hedefine çiziliyorsa ve tek kare yöntemlerinin zamansal kararlılık katmanı açıksa true
        // (tepki maskesi yazılamadığında, MSAA'da, parçacıklar ekran dikdörtgenlerini bildirir)
        static bool IsStabilityActive();
        // Şu an bu görünümün sahne hedefine çiziliyorsa ve yükseltici iç çözünürlükte çiziyorsa malzeme dokularının mip sapması
        // (log2(iç ölçek), eksi); yerel çözünürlükte / süper örneklemede 0
        static float GetCurrentTextureLodBias();
        // Şu an sahne hedefine çizilen görünüm (Renderer3D hareket maskesi anahtarı)
        static const void* GetCurrentStack();
        // Şu an bu görünümün (çok örneklemesiz) sahne hedefine çiziliyorsa sahne derinliği, değilse 0. Derinlik yazmayan
        // saydam çizimler (parçacıklar) örnekleyebilir: yüzeye yaklaşınca yumuşakça solarlar (soft particles)
        static uint32_t GetCurrentSceneDepth();
        // Şu an çizilen görünümün sahne derinliğinin örnek sayısı (MSAA; EQAA / CSAA'da kapsam örnekleri; görünüm yoksa 1)
        static uint32_t GetCurrentSamples();
        // Son karede çözülen yükseltici ve (310) çıktı çözünürlüğünde yalnız keskinleştiren uzamsal yükseltici (yoksa None)
        UpscalerMode GetResolvedUpscaler() const { return m_Upscaler; }
        UpscalerMode GetSpatialSharpener() const { return m_SpatialSharpener; }
        // TAA tepki maskesi (reactive mask): derinlik / hareket bayrağı yazmayan saydam çizimler (parçacıklar) kapladıkları
        // pikselleri buraya yazar; TAA o piksellerde geçmişe güvenmez. Begin maskenin çerçeve tamponunu bağlar (bu görünümün
        // TAA'lı sahne hedefine çizilmiyorsa 0), End sahne hedefini geri bağlar
        static uint32_t BeginReactiveDraw();
        // Bu görünüm tepki maskesi kullanabiliyor mu (titreşimli tek örnekli sahne hedefi; çerçeve tamponu bağı sorulmaz):
        // hareket eden saydam mesh ekran dikdörtgeni yerine maskeye piksel piksel yazılır
        static bool CanDrawReactive();
        // GBAA / SRAA: bu görünümün opak geometrisi bu karede toplanıp özel gölgelendiriciyle yeniden çizilecek mi (sahne hedefi
        // bağlıyken Renderer3D sorar)
        static bool WantsGeometry();
        // 355: editör ızgarası bu görünümün sahne çiziminde opak çizimlerin kaydını ister (Renderer3D::RenderGeometryDepth ile tam
        // derinlik). Viewport her karede, ızgarayı son görüntünün üstüne çizip çizmediğine göre ayarlar
        void SetWantDepthReplay(bool want) { m_WantDepthReplay = want; }
        static void EndReactiveDraw();
        // SSR normal/pürüzlülük tamponu (yoksa 0)
        uint32_t GetSceneNormalTexture() const;
        // Güneş gölgesi (0 gölge .. 1 aydınlık), TAA açıkken: gölgesi değişen yüzey geçmişe güvenmez
        uint32_t GetSceneShadowMaskTexture() const;
        // 290: sahnenin dolaylı aydınlığı (4. ek, AO açıkken; PBRForwardFragment.glsl): AO yalnız buna uygulanır
        uint32_t GetSceneIndirectTexture() const;
        // Renderer3D::BeginScene (sahne hedefi bağlı, görünümün temizlemesinden sonra): dolaylı aydınlık ekini 0'a temizler (onu yazmayan
        // gölgelendiricilerin pikseline AO uygulanmaz; genel temizleme arka plan rengini yazıyordu)
        static void PrepareCurrentScene();
        // SSGI albedo tamponu (yoksa 0)
        uint32_t GetSceneAlbedoTexture() const;

    private:
        struct RenderTarget
        {
            uint32_t Framebuffer = 0;
            uint32_t Texture = 0;
            uint32_t Width = 0;
            uint32_t Height = 0;
        };

        void CreateTarget(RenderTarget& rt, uint32_t width, uint32_t height, uint32_t internalFormat);
        void DestroyTarget(RenderTarget& rt);
        void ReleaseCloudDome(RenderTarget& rt);
        void EnsureTargets(uint32_t width, uint32_t height);
        // Kenar yumuşatma ve yükseltme: seçilen yöntemlerin bu karedeki gerçek uygulaması (ortografik kamera, nokta büyütme,
        // sistemde olmayan yöntem, eski sahnelerin AA listesindeki yükselticiler)
        void ResolveAntiAliasing(const PostProcessSettings& settings, const RenderCamera& camera, bool litScene);
        // EQAA (AMD) / CSAA (NVIDIA): renk örneğinden fazla kapsam örnekli renderbuffer çerçeve tamponu
        bool CreateCoverageFramebuffer(uint32_t width, uint32_t height);
        void DestroyCoverageFramebuffer();
        // SMAA alan / arama dokuları (Jimenez, External/smaa/Textures)
        void EnsureSMAATextures();
        // NIS katsayı dokuları (2x64 RGBA32F) ve sabit tamponu
        void EnsureNISResources();
        // Nesne hız geçişi (TAA, SMAA T2x): hareket eden opak nesneler m_Velocity'ye; çizildiyse true
        bool RenderObjectVelocity(const RenderCamera& camera);
        // GBAA kenar uzaklığı (RG16F) ya da SRAA çok örnekli normal + derinlik hedefini çizer (son geçişten önce)
        void RenderAAGeometry(const RenderCamera& camera);
        void DestroySRAATargets();
        void EnsureCMAA2Resources(uint32_t width, uint32_t height);
        void DestroyCMAA2Resources();
        // CMAA2'yi texture üzerinde yerinde uygular (RGBA8, iç çözünürlük)
        void RunCMAA2(uint32_t texture);
        // MSAA renk çözümü (ton eşleme ağırlıklı; TXAA'da geniş çadır süzgeci)
        void ResolveMultisampleColor();
        void RunSSAO(const PostProcessSettings& settings, const RenderCamera& camera, float time);
        void RunBloom(const PostProcessSettings& settings);
        // target / source: başka hedefe başka HDR girdisiyle (354: kısa ışık değişimi çıkarılmış görüntü); varsayılan m_LDR ve sahne
        void RunComposite(const PostProcessSettings& settings, float time, RenderTarget* target = nullptr, uint32_t source = 0);
        // 354 / 338: kısa ışık değişimi çıkarılmış görüntü m_LDRUnlit'e (kısa değişim varsa true)
        bool RenderTransientSplit(const PostProcessSettings& settings, bool historyValid);
        void RunFinal(const PostProcessSettings& settings, uint32_t outputFramebuffer, const int outputViewport[4]);
        // Zamansal yükselticinin çıktısı için kamera dururken titreşim tutucu (FSR2Hold.cqsh); sonuç dokusu. owner: 1 FSR 2, 2 SGSR 2, 3 TAA (NIS'ten önce)
        uint32_t RunStillHold(int owner, uint32_t source, uint32_t w, uint32_t h, uint32_t reactive, uint32_t motion, bool still, bool reset);
        // 310 / 149: zamansal yükselticinin çıktısına (çıktı çözünürlüğünde) seçilen uzamsal yükselticinin keskinleştirmesi (NIS -> NVSharpen,
        // FSR 1 -> RCAS, CAS -> CAS); m_SpatialSharpener yoksa source döner
        uint32_t RunSpatialSharpener(uint32_t source, uint32_t w, uint32_t h, float sharpness);

        // Unreal render paketi (PostProcessEffects.cpp): SSR + hacimsel sis/bulut birleştirme, TAA, alan derinliği,
        // hareket bulanıklığı, otomatik pozlama. Her biri yalnızca açıkken çalışır ve hedeflerini ilk kullanımda kurar.
        void RunSceneEffects(const PostProcessSettings& settings, const RenderCamera& camera, float time);
        void ApplyAOViewBeforeAA();   // 363
        void RunTAA(const PostProcessSettings& settings, const RenderCamera& camera);
        void RunDepthOfField(const PostProcessSettings& settings, const RenderCamera& camera);
        void RunMotionBlur(const PostProcessSettings& settings, const RenderCamera& camera);
        void RunAutoExposure(const PostProcessSettings& settings, float deltaTime);
        void EnsureTarget(RenderTarget& rt, uint32_t width, uint32_t height, uint32_t internalFormat);
        RenderTarget& NextHDRTarget();
        // Full Screen Pass (Image Effect Shader): kaynak doku -> hedef
        bool RunFullScreenPass(const struct FullScreenPassEntry& pass, uint32_t source, RenderTarget& target, float time);
        RenderTarget m_AfterPass[2];
        glm::mat4 JitteredProjection(const RenderCamera& camera) const;
        // Kamera bu karede duruyor mu: görüş-izdüşüm önceki kareyle aynı ya da ekrandaki kayma (köşeler ve merkez, ~2 m / ~20 m / uzak
        // düzlemde) 0.05 pikselin altında (327 / 328: nişan / göz yüksekliği gibi üstel yaklaşan değerler kamerayı 50+ kare boyunca
        // piksel altı oynatıyor, zamansal yöntemler bu sürede hareket yoluyla çizip küplerin arasını titretiyordu)
        bool IsCameraStill(const glm::mat4& viewProj) const;
        uint32_t RunEdgeMask(uint32_t w, uint32_t h);
        void ReleaseEffectTargets();

        std::shared_ptr<Framebuffer> m_SceneFramebuffer;     // MSAA olabilir
        std::shared_ptr<Framebuffer> m_ResolvedFramebuffer;  // MSAA çözülmüş (yoksa null)
        RenderTarget m_AO;        // yarım çözünürlük: ışın izlemeli AO
        RenderTarget m_AOFull;    // tam çözünürlük: SSAO (326)
        RenderTarget m_AOBlur;    // bulanıklaştırılmış örtü, kaynağın çözünürlüğünde
        std::vector<RenderTarget> m_BloomMips;   // aşağı örnekleme zinciri
        std::vector<RenderTarget> m_BloomUp;     // yukarı örnekleme zinciri (geri besleme döngüsü olmasın)
        RenderTarget m_LDR;
        // 354: FSR AA'da kısa ışık değişiminin (namlu alevi) katkısı çıkarılmış HDR sahne ve onun Composite çıktısı (FSR 2'nin girdisi),
        // FSR 2 çıktısına ışıklı / ışıksız farkı eklenmiş gösterim
        RenderTarget m_TransientHDR, m_LDRUnlit, m_FSR2Display;
        RenderTarget m_TAAUTransientDisplay;   // 338: TAAU'nun ışıksız çıktısı + kısa ışık değişimi farkı
        RenderTarget m_TAAUTransientInput;     // 338: kenar yumuşatılmış girdi - kısa ışık değişimi farkı
        float m_CompositeTime = 0.0f;
        uint32_t m_DitherFrame = 0;   // 336: Composite'in titreşim deseninin kare sırası (ışıksız ikinci Composite aynısını kullanır)
        bool m_DitherAnimate = false;   // titreşimli zamansal yöntemde kamera hareket ediyor: desen kayar; dururken sabit (kareler bit bit aynı)
        glm::mat4 m_DitherPrevViewProj{ 1.0f };
        bool m_DitherPrevValid = false;
        RenderTarget m_SMAAEdges;
        RenderTarget m_SMAAWeights;    // SMAA / MLAA karışım ağırlıkları
        RenderTarget m_Temp;
        RenderTarget m_Temp2;          // iç çözünürlükte ikinci LDR ara hedef (zincirli son geçişler)
        RenderTarget m_Upscale;        // çıktı çözünürlüğünde ara hedef (FSR: EASU -> RCAS)
        uint32_t m_SMAAAreaTex = 0, m_SMAASearchTex = 0;
        uint32_t m_NISCoefScaler = 0, m_NISCoefUSM = 0, m_NISConstants = 0;   // NVIDIA Image Scaling katsayı dokuları + sabitler
        // Intel CMAA2 çalışma kaynakları (iç çözünürlükte): kenar ve liste başı dokuları (R32UI), tamponlar (şekil adayları,
        // ertelenmiş karışım konumları, karışım öğeleri, sayaçlar, dolaylı gönderim argümanları)
        uint32_t m_CMAA2Edges = 0, m_CMAA2Heads = 0;
        uint32_t m_CMAA2Buffers[5] = {};
        uint32_t m_CMAA2Width = 0, m_CMAA2Height = 0;
        // SMAA T2x: iki karenin SMAA çıktısı (LDR, alfa: hız büyüklüğü); T2x ve TAAU çözümü için bu karenin matrisleri / hız durumu
        RenderTarget m_T2xHistory[2];
        int m_T2xIndex = 0;
        bool m_T2xValid = false;
        bool m_FinalHasVelocity = false;
        glm::mat4 m_FinalInvViewProj{ 1.0f };
        glm::vec3 m_FinalCameraPos{ 0.0f };
        // AMD FSR 2 (Upscaling > FSR 2, Anti-Aliasing > FSR AA): bağlam, tam ekran hareket vektörleri, çıktı ve kamera bilgisi
        std::unique_ptr<FSR2Upscaler> m_FSR2;
        // NVIDIA DLSS / DLAA (isteğe bağlı eklenti, Upscalers/DLSSUpscaler): FSR 2 ile aynı girdiler
        std::unique_ptr<DLSSUpscaler> m_DLSS;
        RenderTarget m_DLSSOutput;
        bool m_UseDLSS = false;
        bool m_DLSSValid = false;
        // Intel XeSS / XeSS AA (Windows, libxess.dll; Upscalers/XeSSUpscaler)
        std::unique_ptr<XeSSUpscaler> m_XeSS;
        RenderTarget m_XeSSOutput;
        bool m_UseXeSS = false;
        bool m_XeSSValid = false;
        // Apple MetalFX (Metal arka ucu; Upscalers/MetalFXUpscaler)
        std::unique_ptr<MetalFXUpscaler> m_MetalFX;
        RenderTarget m_MetalFXOutput;
        bool m_UseMetalFX = false;
        bool m_MetalFXValid = false;
        RenderTarget m_MotionVectors;
        RenderTarget m_FSR2Reactive;    // FSR 2 tepki maskesi: m_Reactive + hareket eden nesnelerin gölge hacimleri (R8)
        RenderTarget m_FSR2PrevShadow;  // önceki karenin güneş gölgesi (FSR 2 tepki maskesi: gölgesi değişen pikseller)
        RenderTarget m_FSR2Output;
        // FSR AA kamera dururken ince boşluk tutucu (260): gösterilen renk + durum (ortalama, varyans), iki durum dönüşümlü
        RenderTarget m_FSR2Hold;
        RenderTarget m_SpatialHold;   // 285: FSR AA + uzamsal yükseltici: tutucudan önce çıktı boyutundaki görüntü
        RenderTarget m_FSR2HoldState[2];       // FSR AA kenar ortalaması (rgb)
        uint32_t m_FSR2HoldIndex = 0;
        uint32_t m_FSR2HoldFramebuffer[2] = { 0, 0 };
        // 354: FSR AA'da kısa ışık değişimi (namlu alevi) FSR 2'nin geçmişine yazılmaz (ffx_fsr2_accumulate.h, FSR2FreezeMask.cqsh)
        RenderTarget m_FSR2FreezeMask;  // donmayan pikseller: kendi hızıyla hareket eden nesneler (iç çözünürlük, R8)
        int m_FSR2LightChangeFrames = 0;
        int m_FSR2LightingState = -1;   // -1: bu karede tüketilmedi; 0 / 1: FSR 2 bloğu tüketti (tutucu aynı değeri kullanır)
        bool m_FSR2HoldValid = false;
        int m_FSR2HoldOwner = 0;
        uint32_t m_FSR2HoldFrame = 0;
        uint32_t m_FSR2HoldStillFrames = 0;
        bool m_TAALightingChanged = false;     // RunTAA bu karede ışık değişimi gördü (RunStillHold owner 3)               // 1 FSR 2, 2 SGSR 2 (durum başka yükselticinin çıktısıyla karışmasın)
        // Ekranda 0.02 pikselden az kayan kamera (oyundaki karakter denetleyicisinin kayan nokta kıpırtısı katı m_CameraStill'i bozar)
        bool m_CameraNearlyStill = false;
        // FSR AA + uzamsal yükseltici (NIS, FSR 1, CAS ...): FSR 2 iç çözünürlükte kenar yumuşatır, büyütmeyi seçilen yükseltici yapar
        // (TAA + NIS gibi). Eskiden FSR 2 kendisi büyütüp RCAS ile keskinleştiriyor, seçilen yükseltici hiç çalışmıyordu (260)
        bool m_FSR2AtRenderRes = false;
        bool m_UseFSR2 = false;
        // GBAA / SRAA geometri geçişi
        bool m_WantGeometry = false;      // sonraki kare için istek
        bool m_WantDepthReplay = false;   // editör ızgarasının tam derinliği (yalnız çizim kaydı; GBAA / SRAA hedefleri kurulmaz)
        bool m_WantDepthReplayTAAU = false;   // TAAU'nun tam derinliği (geçen kare TAAU çalıştı)
        bool m_GeometryReady = false;     // bu karenin hedefi çizildi
        RenderTarget m_GBAAEdges;
        uint32_t m_GeometryFramebuffer = 0;
        uint32_t m_SRAAFramebuffer = 0, m_SRAANormalMS = 0, m_SRAADepthMS = 0;
        uint32_t m_SRAAWidth = 0, m_SRAAHeight = 0;
        bool m_FSR2Valid = false;
        float m_FinalNear = 0.1f, m_FinalFar = 1000.0f, m_FinalFovY = 1.0f;
        // TAAU: çıktı çözünürlüğünde geçmiş (RGBA16F, LDR)
        RenderTarget m_TAAUHistory[2];
        RenderTarget m_TAAURejectAA;
        float m_TAAUMotionPeak = 0.0f;       // 341: son hareketin karede en büyük ekran kayması (iç piksel)
        bool m_TAAUWasStill = true, m_TAAUSettleReset = false;
        float m_TAAULastMotionPeak = 0.0f;   // durmadan önceki hareketin en büyük kayması
        int m_TAAUStillFrames = 0;           // kamera kaç karedir duruyor
        RenderTarget m_TAAUExactFar;         // 334: iki yüzeyli pikselin uzak yüzeyinin rengi (ExactFill.cqsh)
        RenderTarget m_TAAUShadowMask;       // 386: hareket eden gölge hacmi maskesi (iç çözünürlük, MovingShadowMask.cqsh)
        RenderTarget m_TAAUFarHist[2];       // 352: iki yüzeyli piksellerin uzak yüzey renk geçmişi (ExactFill.cqsh)
        int m_TAAUFarHistIndex = 0;
        bool m_TAAUFarHistValid = false;
        RenderTarget m_TAAUExactHist;        // 352: hareket ederken TAAU'nun geçmişinin Lanczos-3 örneği (ExactFill.cqsh)
        RenderTarget m_TAAUDisplay;          // 338: ışık dondurulan karede gösterilen TAAU çıktısı (geçmiş ışıktan önceki halinde kalır)
        bool m_TAAULightingChanged = false;  // TAAU bu karede ışık değişimini tüketti (RunStillHold owner 4)
        // 367: distance fog changes with the camera position; the composite also renders this frame with the previous camera's fog amount
        // and writes the display-space difference (internal resolution), TAAU adds it to the reprojected history
        RenderTarget m_FogDelta;
        bool m_FogDeltaValid = false;        // written by this frame's composite
        bool m_WantFogDelta = false;         // the TAAU path runs (decided at the end of the previous frame)
        bool m_FogDeltaRun = false;          // set before the composite: write the fog difference this frame
        glm::mat4 m_FogInvViewProj{ 1.0f };  // this frame's jittered inverse view-projection (scene depth -> world)
        glm::vec3 m_FogCameraPos{ 0.0f }, m_FogPrevCameraPos{ 0.0f };
        // Titreşim evre sayısı: yerel TAA 16, TAAU 8 x (çıktı / iç)² (en az 16, en çok 64)
        uint32_t JitterPhaseCount() const
        {
            if (m_RenderScale >= 0.999f)
                return 16u;
            const float r = 1.0f / std::max(m_RenderScale, 0.25f);
            return std::clamp((uint32_t)std::ceil(8.0f * r * r), 16u, 64u);
        }                  // 292: TAAU çıktısı, geçmişi yeni reddedilen piksellerde FXAA'lı (Unreal TSR rejection AA)
        int m_TAAUIndex = 0;
        bool m_TAAUValid = false;
        // 334: TAAU'nun tam derinliği (bu ve önceki kare; ExactDepth): iç örneklerin bu karede ıskaladığı ince yüzey (köprünün altındaki
        // gökyüzü şeridi, küplerin arası) gerçekten kaybolan yüzeyden ayrılır
        std::unique_ptr<ExactDepth> m_TAAUExact[2];
        bool m_TAAUExactValid[2] = { false, false };
        int m_TAAUExactIndex = 0;
        glm::mat4 m_TAAUExactViewProj{ 1.0f };   // m_TAAUExact[m_TAAUExactIndex]'in çizildiği görüş-izdüşümü
        uint64_t m_TAAUExactSig = 0;              // ve kayıtlı çizimlerin imzası (Renderer3D::GetGeometryDepthSignature)
        // 399: FSR 2's edges use the exact depth too, in m_TAAUExact[0] (TAAU and FSR 2 never run in the same frame)
        bool m_FSR2ExactValid = false;
        // Snapdragon GSR 2: hareket + derinlik kırpma (iç çözünürlük) ve çıktı çözünürlüğünde geçmiş (RGBA16F, LDR)
        RenderTarget m_SGSR2Motion;
        RenderTarget m_SGSR2History[2];
        int m_SGSR2Index = 0;
        bool m_SGSR2Valid = false;
        int m_SGSR2StillFrames = 0;
        glm::mat4 m_FinalViewProj{ 1.0f };   // bu karenin titreşimsiz görüş-izdüşümü (TAAU açılma testi)
        glm::mat4 m_FinalProjection{ 1.0f }; // bu karenin titreşimsiz izdüşümü (TAAU tam derinliği: görüş uzaklığı)
        // Önceki karenin sahne derinliği (kare sonunda kopyalanır): TAA / TAAU açılma testi. Pikselin kendi noktası önceki karede
        // daha yakın bir yüzeyin arkasındaysa ve o yüzey uzaklaştıysa geçmiş o örtücünündür (arka kenarda iz / çentik)
        uint32_t m_PrevDepth = 0;
        uint32_t m_PrevDepthWidth = 0, m_PrevDepthHeight = 0, m_PrevDepthFormat = 0;
        bool m_PrevDepthValid = false;
        void SavePrevDepth(bool wanted);
        bool PrevDepthUsable() const;
        // Kenar yumuşatma planı (Renderer/AntiAliasing.h): bu karede uygulanan ve sonraki kare için istenen
        AntiAliasingMode m_AAMode = AntiAliasingMode::None;
        float m_LastCameraStep = 0.0f;   // önceki karede kameranın yer değiştirmesi (m): kamera kesmesi algılama
        UpscalerMode m_Upscaler = UpscalerMode::None;
        UpscalerMode m_SpatialSharpener = UpscalerMode::None;   // zamansal AA + uzamsal yükseltici: AA'nın zamansal yükselticisi büyütür,
                                                                // bu yalnız keskinleştirir (310 / 149)
        RenderTarget m_SpatialSharpen;                          // keskinleştiricinin çıktısı (çıktı çözünürlüğünde)
        RenderTarget m_EdgeMask[2];                             // 330: keskinleştirmenin geri alındığı geometrik kenar maskesi (EdgeMask.cqsh)
        int m_EdgeMaskIndex = 0;
        bool m_EdgeMaskValid = false;
        bool m_CASSharpen = false;                                 // keskinleştirme AMD CAS ile
        float m_CASStrength = 0.0f;
        float m_RenderScale = 1.0f, m_WantRenderScale = 1.0f;     // iç çözünürlük / çıktı çözünürlüğü
        uint32_t m_OutputWidth = 0, m_OutputHeight = 0;           // panelin gerçek boyutu
        bool m_SampleShading = false, m_WantSampleShading = false; // SGSSAA / RGSS: her MSAA örneğinde gölgelendirme
        uint32_t m_CoverageSamples = 0, m_WantCoverageSamples = 0; // EQAA / CSAA kapsam örneği (0 = kapalı)
        uint32_t m_CoverageColorSamples = 0;
        bool m_CoverageNV = false;                                 // CSAA (NV) mı EQAA (AMD) mı
        uint32_t m_CoverageFramebuffer = 0;
        std::vector<uint32_t> m_CoverageRenderbuffers;
        std::vector<uint32_t> m_CoverageFormats;
        uint32_t m_CoverageWidth = 0, m_CoverageHeight = 0;
        // Hedef havuzu (347 / 350 / 346): yeniden kurulan sahne hedefleri, EQAA / CSAA kapsam tamponları ve efekt hedefleri hemen
        // silinmez; aynı boyut ve biçim yeniden istenince yenisi ayrılmadan kullanılır. Bkz. EnsureTargets
        struct PooledTarget { RenderTarget Rt; uint32_t Format = 0; uint64_t Bytes = 0; uint32_t Clock = 0; };
        struct PooledScene { std::shared_ptr<Framebuffer> Scene, Resolved; uint32_t Clock = 0; };
        struct PooledCoverage { uint32_t Fbo = 0; std::vector<uint32_t> Rbs; std::vector<uint32_t> Formats; uint32_t W = 0, H = 0, Coverage = 0, Color = 0; bool NV = false; uint32_t Clock = 0; };
        std::vector<PooledTarget> m_TargetPool;
        std::vector<PooledScene> m_ScenePool;
        std::vector<PooledCoverage> m_CoveragePool;
        uint32_t m_PoolClock = 0;      // EndScene sayacı (havuzdaki hedefin yaşı)
        bool m_PoolDisabled = false;   // yıkıcıda hedefler gerçekten silinir
        void TrimTargetPools(bool all);
        bool m_TXAA = false, m_WantTXAA = false;                   // MSAA + TAA (titreşim MSAA ile birlikte)
        bool m_MultisampleTAA = false, m_WantMultisampleTAA = false;   // Temporal Stability: MSAA / CSAA / EQAA / RGSS / SGSSAA + TAA çözümü
        bool IsSceneDrawTarget(uint32_t framebuffer) const;        // bu kare sahnenin çizildiği çerçeve tamponu (EQAA / CSAA: kapsam örnekli olan)
        int m_TAAVariant = 0, m_WantTAAVariant = 0;                // 0 TAA, 1 TSAA, 2 TSSAA
        uint32_t m_SamplePositionsFor = 0;                         // u_SamplePos önbelleğinin örnek sayısı
        float m_SamplePositions[32] = {};
        uint32_t m_BloomResult = 0;
        bool m_AOValid = false;
        bool m_LitScene = true;
        bool m_PointUpscale = false;   // Pixel Perfect Camera: düşük çözünürlüklü sahne en yakın komşu ile büyütülür
        uint32_t m_Width = 0;
        uint32_t m_Height = 0;
        uint32_t m_Samples = 1;
        uint32_t m_WantSamples = 1;

        // Efekt zinciri
        uint32_t m_Source = 0;          // zincirin şu anki HDR kaynağı (sahne ya da bir efekt çıktısı)
        bool m_AOApplied = false;       // AO sahne efektlerinde uygulandı (birleştirmede tekrar uygulanmaz)
        bool m_AOView = false;          // 317: Ambient Occlusion hata ayıklama görünümü
        bool m_DebugViewAA = false;     // 363: debug view with effects off keeps the anti-aliasing / upscaler (SetDebugViewAntiAliasing)
        RenderTarget m_HDR[2];          // RGBA16F ara hedefler (sırayla)
        RenderTarget m_SSR, m_Fog, m_Clouds, m_DOFHalf, m_DOFBlur;
        RenderTarget m_History[2];      // TAA geçmişi
        int m_HistoryIndex = 0;
        // TAA tutarsızlık sayacı (R16F, geçmişle aynı sırada): geçmiş kaç karedir üst üste komşuluk kutusunun dışında.
        // Jitter titremesi bir kare tutar bir kare tutmaz (güven sürer); hareket eden gölge üst üste tutmaz (güven kalkar)
        RenderTarget m_TAAState[2];
        RenderTarget m_TAACoverage[2];      // 356: yerel TAA'nın birikmiş geometri kapsaması (Composite'te ton eşleyici tabanı)
        bool m_TAACoverageValid = false;
        uint64_t m_TAACoverageFrame = ~0ull;
        uint32_t m_TAAFramebuffer[2] = { 0, 0 };     // renk 0: geçmiş, renk 1: durum
        // Zamansal kararlılık (tek kare yöntemleri): önceki çıktı + durum (titreme puanı, en yakın uzaklık), sıra sıra
        RenderTarget m_StabHistory[2];
        RenderTarget m_StabState[2];
        uint32_t m_StabFramebuffer[2] = { 0, 0 };
        uint32_t m_StabIndex = 0;
        bool m_StabValid = false;
        bool m_WantStability = false;   // sonraki karede kararlılık katmanı (hareket verisi toplanır)
        bool m_StabilityActive = false; // bu kare
        glm::mat4 m_StabInvViewProj{ 1.0f };   // kararlılık katmanı: bu karenin titreşimsiz ters görüş-izdüşümü
        RenderTarget m_TAADisplay;                    // duman / kıvılcım / alev olan karede gösterilen görüntü (bunlar geçmişe yazılmaz)
        int m_LightChangeFrames = 0;                  // üst üste kaç karedir bir ışığın gücü değişiyor
        RenderTarget m_TAADebug;                      // r.TAADebug: renk 2, pikselin geçmiş yolu (yalnız gösterilir)
        RenderTarget m_Reactive;                      // TAA tepki maskesi (R8): parçacıkların kapladığı pikseller
        uint32_t m_ReactiveFramebuffer = 0;           // renk: m_Reactive, derinlik: sahne derinliği (salt okunur)
        bool m_ReactiveUsed = false;                  // bu karede maskeye çizildi (ilk çizimde temizlenir)
        RenderTarget m_Velocity;                      // nesne hareket vektörleri (RGBA16F: xy uv hızı, z 1 kesin / 0.5 yaklaşık)
        uint32_t m_VelocityFramebuffer = 0;           // renk: m_Velocity, derinlik: sahne derinliği (salt okunur)
        bool m_HistoryValid = false;
        // 386: görünüm yalnız yeniden boyutlandı (ör. Maximize On Play): yerel TAA'nın geçmişi atılmaz, ilk karede eski boyutundaki dokudan
        // (UV ile) okunur; ısınma çizimi gerekmez
        bool m_TAACarryPending = false;
        bool m_TAAUCarryPending = false;   // 386: TAAU (TAA + NIS ...) geçmişi yeni çıktı boyutuna ölçeklenip taşınır
        // 386: yerel TAA / TAAU en son hangi karede çalıştı (geçmiş yalnız bir önceki karede çalışan yöntemde taşınır: AA kipi değişirken
        // eski, bayat bir geçmiş geçerli sayılmasın)
        uint32_t m_TAARanFrame = 0xFFFFFFF0u, m_TAAURanFrame = 0xFFFFFFF0u;   // m_FrameIndex ile aynı tür
        uint32_t m_FrameIndex = 0;
        glm::vec2 m_JitterNDC{ 0.0f };
        bool m_JitterActive = false;    // bu karede sahne titreşimli çizildi
        glm::vec2 m_AONearFar{ 0.1f, 1000.0f };   // AO'nun hesaplandığı izdüşümün yakın / uzak düzlemi (326: derinliğe duyarlı büyütme)
        bool m_CameraStill = false;     // bu karede kamera durağan (TAA + FXAA geçişi için)
        bool m_WantTAA = false;         // sonraki karede titreşim uygula
        bool m_WantNormals = false;     // sahne hedefinde SSR normal eki
        bool m_HasNormals = false;
        bool m_WantAlbedo = false;      // SSGI albedo eki (normal ekiyle birlikte)
        bool m_HasAlbedo = false;
        bool m_HasShadowMask = false;
        bool m_WantIndirect = false;    // 290: AO açık: dolaylı aydınlık eki (4)
        bool m_HasIndirect = false;
        bool m_IndirectClearPending = false;
        RenderTarget m_GI, m_GITemp, m_GIHistory[2];
        int m_GIHistoryIndex = 0;
        bool m_GIHistoryValid = false;
        int m_SyncAfterRebuild = 0;     // sahne hedefleri yeni kuruldu: sonraki 3 karede sahne çiziminden sonra GPU beklenir (EndScene)
        RenderTarget m_SSRHit;          // SSR isabet uzaklığı (m_SSR çerçeve tamponunun ikinci eki)
        RenderTarget m_SSRHistory[2];   // SSR zamansal birikimi (m_SSR bu karenin izi)
        int m_SSRHistoryIndex = 0;
        bool m_SSRHistoryValid = false;
        glm::mat4 m_PrevViewProj{ 1.0f };
        bool m_HasPrevViewProj = false;
        float m_LastTime = -1.0f;
        glm::vec2 m_CloudWind{ 0.0f };
        RenderTarget m_CloudHistory[2];         // bulutların zamansal birikimi (çeyrek çözünürlük)
        int m_CloudHistoryIndex = 0;
        bool m_CloudHistoryValid = false;
        glm::mat4 m_PrevCloudViewProj{ 1.0f };  // önceki karede bulutların hesaplandığı matris
        // 360: bulut kubbesi (yön uzayı, çıkış yüksekliğine göre 1024 / 2048 / 4096 x 1/4): her karede 1/16'sı güncellenir; ayar / büyük güneş /
        // yükseklik değişiminde yeniden başlar
        RenderTarget m_CloudDome;
        RenderTarget m_CloudDomeUpdate;      // blok başına bu karenin değeri (kubbenin 1/4 x 1/4'ü)
        bool m_CloudDomeValid = false;
        uint32_t m_CloudDomeFrame = 0;
        uint32_t m_CloudDomeHiddenFresh = 0; // görünmeyen texel'ler bu kadar kare daha ağırlık 1 ile (yeniden başladıktan sonra bir tur)
        uint64_t m_CloudDomeKey = 0;
        glm::vec3 m_CloudDomeSun{ 0.0f };
        float m_CloudDomeHeight = 0.0f;
        float m_DeltaTime = 0.0f;
        double m_LastRunSeconds = -1.0;   // bu yığının en son çalıştığı an (s, tekdüze saat): bayat geçmiş testi
        uint64_t m_LastRunFrame = UINT64_MAX;   // bu yığının en son çalıştığı uygulama karesi (TimeManager::GetFrameCount)
        uint32_t m_LumTexture = 0, m_LumFramebuffer = 0;
        RenderTarget m_Adapt[2];
        int m_AdaptIndex = 0;
        bool m_AdaptValid = false;
        bool m_UseAutoExposure = false;
        bool m_HoldTemporalHistory = false;
        // TakeTemporalWarmup: bu karede bir zamansal yöntem geçmişsiz başladı / sebep kamera kesmesi
        bool m_TemporalRestarted = false;
        bool m_SizeOnlyRebuild = false;   // bu karede sahne hedefleri yalnız boyut değiştiği için yeniden kuruldu (TakeTemporalWarmup okur)
        bool m_CameraCutFrame = false;
        void NoteTemporalStart(bool historyValid)
        {
            if (!historyValid)
            {
                m_TemporalRestarted = true;
                m_LastTemporalStartFrame = m_FrameIndex;
            }
        }
        uint64_t m_LastTemporalStartFrame = 0;   // zamansal yöntemin son geçmişsiz başladığı kare (386: yayılan ısınma yalnız oturmuş geçmişte)
        // 345: sahnenin çizim yapılandırması (iç çözünürlük, titreşim, örnek sayıları, ekler) bir önceki karenin Render'ında belirlenir ve
        // BeginScene'de uygulanır. Görünüm bir süre çizilmeyince (Play'de Game sekmesi arkadaydı) ya da ayar değişince ilk kare eski
        // yapılandırmayla çizilir; Render'da istek değiştiyse kare bayatlamıştır, görünüm onu (TakeTemporalWarmup) hemen yeniden çizer
        struct SceneConfig
        {
            float RenderScale = 1.0f;
            uint32_t Samples = 1, CoverageSamples = 0;
            int TAAVariant = 0;
            bool Jitter = false, SampleShading = false, TXAA = false, MultisampleTAA = false, Stability = false, Normals = false, Albedo = false, Geometry = false,
                 Indirect = false;
            bool operator==(const SceneConfig& o) const
            {
                return RenderScale == o.RenderScale && Samples == o.Samples && CoverageSamples == o.CoverageSamples && TAAVariant == o.TAAVariant &&
                       Jitter == o.Jitter && SampleShading == o.SampleShading && TXAA == o.TXAA && MultisampleTAA == o.MultisampleTAA &&
                       Stability == o.Stability && Normals == o.Normals && Albedo == o.Albedo && Geometry == o.Geometry && Indirect == o.Indirect;
            }
        };
        SceneConfig WantedSceneConfig() const;
        SceneConfig m_BeganConfig;
        bool m_BeganConfigValid = false;
        bool m_ConfigStale = false;
        bool m_TAAResolved = false;
    };

    class CQ_API PostProcess
    {
    public:
        static void Init();
        static void Shutdown();

        // Varsayılan yığın (runtime oyun penceresi ve eski kod için)
        static PostProcessStack& Default();

        // ---- Eski statik API (Default() yığınına yönlendirilir)
        static void BeginScene(uint32_t width, uint32_t height);
        static void EndScene();
        static void ApplyFXAA();
        static void ApplySMAA();
        static void ApplyHaloFlare(const glm::vec2& lightScreenPos, const glm::vec3& lightColor,
                                   bool lightVisible, bool haloEnabled, std::shared_ptr<class Texture2D> haloTexture,
                                   float haloStrength, bool flareEnabled, float flareStrength,
                                   const std::vector<struct Scene::FlareElement>& flareElements);
        static std::shared_ptr<Framebuffer> GetSceneFramebuffer() { return Default().GetSceneFramebuffer(); }
        static uint32_t GetFinalTextureID() { return Default().GetSceneColorTexture(); }

        // Paylaşılan kaynaklar
        static void DrawFullscreenQuad();
        static std::shared_ptr<Shader> GetShader(const char* name);
        // Full Screen Pass shader'ının son derleme hatası (Inspector gösterir)
        static std::string GetFullScreenPassError(const std::string& path);
    };
}
