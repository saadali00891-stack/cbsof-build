#pragma once
// RT5682 Jack Detection - replaces DA7219 AAD
// RT5682 uses JD_CTRL + IRQ + SAR for jack detect

#define RT5682_AAD_JACK_INSERTED          0x0001
#define RT5682_AAD_JACK_REMOVED           0x0000

#define RT5682_JD_SAR_ADC_MASK            0x03FF
#define RT5682_JD_BUTTON_MASK             0x0007

// For compatibility with old code - map old names to RT5682
#define RT5682_ACCDET_EN_MASK             0x0001
#define RT5682_JACK_INSERTION_STS_MASK   0x0001
#define RT5682_JACK_TYPE_STS_MASK         0x0002

#define RT5682_AAD_MAX_BUTTONS            4