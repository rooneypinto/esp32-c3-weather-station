# ClimaPro — ESP32-C3 Weather, Air Quality & Hazard Station

Estação meteorológica, qualidade do ar, pólen e monitoramento de riscos/catástrofes com interface estilo app de smartphone para a placa **Waveshare ESP32-C3-LCD-1.47** (display IPS 1.47" 172×320 ST7789 + expansor I2C).

## Recursos

- **6 telas com tipografia grande (Helvetica / U8g2) e tema dinâmico dia/noite:**
  1. **Clima Agora:** ícone vetorial, temperatura em destaque (`30px`), condição, sensação térmica, máx/mín e badge automático de alerta.
  2. **Próximas 12 Horas:** curva de temperatura + gráfico de barras de chance de chuva.
  3. **Sol & Atmosfera:** arco solar com nascer/pôr do sol, vento, rajadas, umidade e pressão atmosférica.
  4. **Riscos & Alertas:** índice de risco de incêndio florestal (`0–100`), alertas de clima extremo (tempestade, calor/frio extremo, vento forte, chuva intensa) e terremotos em tempo real num raio de 500 km via **USGS**.
  5. **Ar, UV & Pólen:** índice europeu **EAQI** com barra multicolorida, **PM2.5**, **Índice UV** e pólen europeu (Gramíneas, Bétula, Amieiro).
  6. **Próximos 3 Dias:** previsão resumida com ícone, chance de chuva e máx/mín.
- **Bilíngue (Português / English):** troca instantânea pelo painel web, salva em NVS.
- **Brilho automático PWM:** modo noturno suave (`30%`) e diurno (`65%`), com controle manual (`15%`, `35%`, `65%`, `90%`).
- **Painel Web pelo celular (`http://climapro.local`):** muda idioma, cidade (com busca por nome), brilho, páginas, pausa da rotação e redes Wi-Fi.
- **Múltiplas redes Wi-Fi + Portal Cativo:** salva até 4 redes (ex.: casa + hotspot do celular). Se nenhuma estiver disponível — ou ao segurar `BOOT` por 3s — cria o AP **`ClimaPro-Setup`** (`192.168.4.1`).
- **Botão `BOOT`:**
  - Clique curto: próxima tela
  - Segurar ~1s: alterna brilho
  - Segurar 3s: entra no modo de configuração Wi-Fi

## APIs utilizadas (gratuitas, sem chave)

- [Open-Meteo Forecast API](https://open-meteo.com/)
- [Open-Meteo Air Quality & Pollen API](https://open-meteo.com/en/docs/air-quality-api)
- [USGS Earthquake Hazards API](https://earthquake.usgs.gov/fdsnws/event/1/)

## Como compilar (Arduino IDE / arduino-cli)

1. Instale as bibliotecas:
   - `GFX Library for Arduino` (Moon On Our Nation)
   - `U8g2`
   - `ArduinoJson` (v7)
2. *(Opcional)* Copie `secrets.example.h` para `secrets.h` para definir um Wi-Fi padrão (ou configure pelo celular via `ClimaPro-Setup` no primeiro boot).
3. Configurações da placa:
   - **Board:** `ESP32C3 Dev Module`
   - **USB CDC On Boot:** `Enabled`
   - **Partition Scheme:** `Huge APP (3MB No OTA/1MB SPIFFS)`
