/* Renders a short demo of the core to a 16-bit mono WAV file. */
#include "tandem/synth.h"

#include <stdint.h>
#include <stdio.h>

#define SR 48000
#define BLOCK 480 /* 10 ms */

static void put(FILE *f, uint32_t v, int bytes)
{
    while (bytes--) { fputc((int)(v & 0xff), f); v >>= 8; }
}

int main(int argc, char **argv)
{
    static const int melody[] = { 36, 48, 43, 39, 36, 46, 41, 43 };
    const int blocks = 2400; /* 24 s */
    FILE *f = fopen(argc > 1 ? argv[1] : "demo.wav", "wb");
    tandem_synth *s = tandem_create(SR, 2);
    float out[BLOCK];
    int b, i;

    if (f == NULL || s == NULL)
        return 1;
    fwrite("RIFF", 1, 4, f); put(f, 36 + blocks * BLOCK * 2, 4);
    fwrite("WAVEfmt ", 1, 8, f); put(f, 16, 4); put(f, 1, 2); put(f, 1, 2);
    put(f, SR, 4); put(f, SR * 2, 4); put(f, 2, 2); put(f, 16, 2);
    fwrite("data", 1, 4, f); put(f, blocks * BLOCK * 2, 4);

    tandem_set_param(s, TANDEM_VCO2_FREQ, 392.0f); /* a fifth above */
    for (b = 0; b < blocks; ++b) {
        const int section = b / 800;
        if (b == 800) {   /* PWM and resonance */
            tandem_set_param(s, TANDEM_VCO1_WAVE, TANDEM_WAVE_PWM);
            tandem_set_param(s, TANDEM_VCO2_WAVE, TANDEM_WAVE_PWM);
            tandem_set_param(s, TANDEM_VCO2_PWM_DIVIDE, 3);
            tandem_set_param(s, TANDEM_RESONANCE, 0.7f);
            tandem_set_param(s, TANDEM_CUTOFF, 400.0f);
        }
        if (b == 1600) {  /* held drone with a cutoff sweep */
            tandem_set_param(s, TANDEM_VCO2_FREQ, 263.0f);
            tandem_set_param(s, TANDEM_EG_AMOUNT, 0.0f);
            tandem_note_on(s, 36);
            tandem_set_gate(s, 1);
        }
        if (section < 2 && b % 100 == 0)
            tandem_note_on(s, melody[(b / 100) % 8]);
        if (section == 2) {
            const int x = b - 1600;
            tandem_set_param(s, TANDEM_CUTOFF,
                             tandem_param_from_normalised(TANDEM_CUTOFF, 0.25f + 0.55f * (x < 400 ? x : 800 - x) / 400.0f));
            if (x == 650)
                tandem_set_gate(s, 0);
        }
        tandem_process(s, out, BLOCK);
        for (i = 0; i < BLOCK; ++i)
            put(f, (uint16_t)(int16_t)(out[i] * 32767.0f), 2);
    }
    tandem_destroy(s);
    return fclose(f) != 0;
}
