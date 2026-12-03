#pragma once

#include "Core/Base/Base.h"

namespace Conqueror
{
    // 375: sistemin dosya iletişim kutusu (NFD) açıkken uygulamanın pencere olayları işlenir. Eskiden GTK iletişim kutusu kendi döngüsünde
    // beklerken editörün penceresi hiçbir olay almıyor, birleştiricinin canlılık yoklamasına (ping) yanıt vermiyordu: GNOME bir iki saniye
    // sonra "ConquerorEngine Yanıtlamıyor" diyordu. Pump iletişim kutusunun döngüsünden sık sık çağrılır: olaylar işlenir (yoklama
    // yanıtlanır), kutu kipli olduğundan editöre giden tuş / fare girdisi atılır, boyut ve kapatma isteği kutu kapanınca uygulanır
    namespace NativeDialog
    {
        // NFD_SetEventPump'a verilir; sıfırdan farklı dönerse açık iletişim kutusu iptal edilir (test: CQ_NATIVE_DIALOG_TEST_CANCEL_MS)
        CQ_API int Pump(void* user);
        // Kutu şu an açık mı (Pump çağrıldı, ana döngüye dönülmedi)
        CQ_API bool Active();
        // Son kapanan kutu: açık kaldığı süre, olayların işlenme sayısı ve iki işleme arasındaki en uzun süre (saniye; test / tanı)
        struct Stats
        {
            uint32_t Dialogs = 0;
            double Seconds = 0.0;
            uint64_t Pumps = 0;
            double MaxGap = 0.0;
        };
        CQ_API Stats LastStats();
    }
}
