#pragma once
// RT5682 / ALC5682 - Realtek Headset Codec
// I2C Address: 0x1A
// Ported from Linux sound/soc/codecs/rt5682.h

#define RT5682_RESET                    0x00
#define RT5682_DAC_ADC_DIG_VOL         0x02
#define RT5682_I2C_CTRL                0x06
#define RT5682_PLL2_1                  0x08
#define RT5682_PLL2_2                  0x09
#define RT5682_PLL2_3                  0x0A
#define RT5682_PLL2_4                  0x0B
#define RT5682_DMIC_CTRL1              0x10
#define RT5682_DMIC_CTRL2              0x11
#define RT5682_DMIC_CTRL3              0x12
#define RT5682_DMIC_CTRL4              0x13
#define RT5682_HP_CTRL_1               0x14
#define RT5682_HP_CTRL_2               0x15
#define RT5682_HP_CALIB_1              0x16
#define RT5682_HP_CALIB_2              0x17
#define RT5682_SIDETONE_CTRL           0x18
#define RT5682_DAC_CTRL                0x19
#define RT5682_ADC_CTRL                0x1A
#define RT5682_DAC1_DIG_VOL            0x1B
#define RT5682_ADC1_DIG_VOL            0x1C
#define RT5682_DAC2_DIG_VOL            0x1D
#define RT5682_ADC2_DIG_VOL            0x1E
#define RT5682_DAC_CTRL_2              0x1F

#define RT5682_STO1_ADC_DIG_VOL        0x20
#define RT5682_MONO_ADC_DIG_VOL        0x21
#define RT5682_STO1_ADC_BOOST          0x22
#define RT5682_STO1_ADC_MIXER          0x23
#define RT5682_STO2_ADC_MIXER          0x24
#define RT5682_ADC_STO2_HP_MIXER       0x25
#define RT5682_DAC_STO1_HP_MIXER       0x26
#define RT5682_HP_VOL                  0x27
#define RT5682_HP_MIXER                0x28
#define RT5682_DAC1_MIXER              0x29
#define RT5682_DAC2_MIXER              0x2A
#define RT5682_ADC1_MIXER              0x2B
#define RT5682_ADC2_MIXER              0x2C

#define RT5682_PWR_ANLG_1              0x2F
#define RT5682_PWR_ANLG_2              0x30
#define RT5682_PWR_ANLG_3              0x31
#define RT5682_PWR_DAC_1               0x32
#define RT5682_PWR_DAC_2               0x33
#define RT5682_PWR_MIXER               0x34
#define RT5682_PWR_VOL                 0x35
#define RT5682_PWR_DIG_1               0x36
#define RT5682_PWR_DIG_2               0x37
#define RT5682_PWR_ANLG_4              0x38
#define RT5682_PWR_ANLG_5              0x39
#define RT5682_PWR_ANLG_6              0x3A

#define RT5682_I2S1_SDP               0x3B
#define RT5682_I2S2_SDP               0x3C
#define RT5682_ADDA_CLK_1             0x3D
#define RT5682_ADDA_CLK_2             0x3E
#define RT5682_PLL1_1                 0x3F
#define RT5682_PLL1_2                 0x40
#define RT5682_PLL1_3                 0x41
#define RT5682_PLL1_4                 0x42
#define RT5682_PLL1_5                 0x43
#define RT5682_PLL1_6                 0x44
#define RT5682_PLL1_7                 0x45
#define RT5682_PLL1_8                 0x46
#define RT5682_PLL1_9                 0x47
#define RT5682_PLL1_10                0x48

#define RT5682_DSP_PATH_1             0x4F
#define RT5682_DSP_PATH_2             0x50

#define RT5682_HP_IMP_SENS_CTRL_1     0x5A
#define RT5682_HP_IMP_SENS_CTRL_2     0x5B
#define RT5682_HP_IMP_SENS_CTRL_3     0x5C
#define RT5682_HP_IMP_SENS_CTRL_4     0x5D
#define RT5682_HP_IMP_SENS_CTRL_5     0x5E
#define RT5682_HP_IMP_SENS_CTRL_6     0x5F
#define RT5682_HP_IMP_SENS_CTRL_7     0x60
#define RT5682_HP_IMP_SENS_CTRL_8     0x61
#define RT5682_HP_IMP_SENS_CTRL_9     0x62
#define RT5682_HP_IMP_SENS_CTRL_10    0x63
#define RT5682_HP_IMP_SENS_CTRL_11    0x64

#define RT5682_JD_CTRL_1              0x6D
#define RT5682_JD_CTRL_2              0x6E
#define RT5682_JD_CTRL_3              0x6F
#define RT5682_JD_CTRL_4              0x70
#define RT5682_JD_CTRL_5              0x71
#define RT5682_JD_CTRL_6              0x72
#define RT5682_JD_CTRL_7              0x73
#define RT5682_JD_CTRL_8              0x74
#define RT5682_JD_CTRL_9              0x75
#define RT5682_JD_CTRL_10             0x76
#define RT5682_JD_CTRL_11             0x77

#define RT5682_IRQ_CTRL_1             0x78
#define RT5682_IRQ_CTRL_2             0x79
#define RT5682_IRQ_CTRL_3             0x7A
#define RT5682_IRQ_CTRL_4             0x7B
#define RT5682_IRQ_CTRL_5             0x7C
#define RT5682_IRQ_CTRL_6             0x7D

#define RT5682_GPIO_CTRL_1            0x7E
#define RT5682_GPIO_CTRL_2            0x7F
#define RT5682_GPIO_CTRL_3            0x80
#define RT5682_GPIO_CTRL_4            0x81
#define RT5682_GPIO_CTRL_5            0x82

#define RT5682_SAR_ILIM_CTRL_1        0x83
#define RT5682_SAR_ILIM_CTRL_2        0x84

#define RT5682_VENDOR_ID              0xFD
#define RT5682_VENDOR_ID_1            0xFE
#define RT5682_VENDOR_ID_2            0xFF

// Vendor ID check - RT5682 should return 0x10EC
#define RT5682_VENDOR_ID_VAL          0x10EC
#define RT5682_DEVICE_ID_VAL          0x5682