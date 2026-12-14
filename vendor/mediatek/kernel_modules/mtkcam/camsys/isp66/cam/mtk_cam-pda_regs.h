/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2024 MediaTek Inc.
 */

#ifndef _MTK_CAM_PDA_REGS_H
#define _MTK_CAM_PDA_REGS_H

/* baseaddr 0X3A560600 */

/* following added manually */
#define REG_PDA_PDA_DEBUG_SEL                 (0x288)
#define REG_PDA_PDA_DEBUG_DATA                (0x2a8)

#define REG_E_PDA_OTF_CFG_0                   (0x600)
#define REG_E_PDA_OTF_CFG_1                   (0x604)
#define REG_E_PDA_OTF_CFG_2                   (0x608)
#define REG_E_PDA_OTF_CFG_3                   (0x60c)
#define REG_E_PDA_OTF_CFG_4                   (0x610)
#define REG_E_PDA_OTF_CFG_5                   (0x614)
#define REG_E_PDA_OTF_CFG_6                   (0x618)

#define REG_E_PDA_OTF_CFG_14                  (0x638)
#define REG_E_PDA_OTF_CFG_15                  (0x63c)
#define REG_E_PDA_OTF_CFG_16                  (0x640)
#define REG_E_PDA_OTF_CFG_17                  (0x644)
#define REG_E_PDA_OTF_CFG_18                  (0x648)
#define REG_E_PDA_OTF_CFG_19                  (0x64c)
#define REG_E_PDA_OTF_CFG_20                  (0x650)
#define REG_E_PDA_OTF_CFG_21                  (0x654)
#define REG_E_PDA_OTF_CFG_22                  (0x658)

#define REG_E_PDA_OTF_CFG_23                  (0x65c)
#define REG_E_PDA_OTF_CFG_24                  (0x660)
#define REG_E_PDA_OTF_CFG_25                  (0x664)
#define REG_E_PDA_OTF_CFG_26                  (0x668)
#define REG_E_PDA_OTF_CFG_27                  (0x66c)
#define REG_E_PDA_OTF_CFG_28                  (0x670)
#define REG_E_PDA_OTF_CFG_29                  (0x674)
#define REG_E_PDA_OTF_CFG_30                  (0x678)
#define REG_E_PDA_OTF_CFG_31                  (0x67c)
#define REG_E_PDA_OTF_CFG_32                  (0x680)
#define REG_E_PDA_OTF_CFG_33                  (0x684)
#define REG_E_PDA_OTF_CFG_34                  (0x688)
#define REG_E_PDA_OTF_CFG_35                  (0x68c)
#define REG_E_PDA_OTF_CFG_36                  (0x690)
#define REG_E_PDA_OTF_CFG_37                  (0x694)
#define REG_E_PDA_OTF_CFG_38                  (0x698)
#define REG_E_PDA_OTF_CFG_39                  (0x69c)

#define REG_E_PDA_OTF_CFG_40                  (0x6a0)
#define REG_E_PDA_OTF_CFG_41                  (0x6a4)
#define REG_E_PDA_OTF_CFG_42                  (0x6a8)
#define REG_E_PDA_OTF_CFG_43                  (0x6ac)

#define REG_E_PDA_OTF_CFG_44                  (0x6b0)
#define REG_E_PDA_OTF_CFG_45                  (0x6b4)
#define REG_E_PDA_OTF_CFG_46                  (0x6b8)
#define REG_E_PDA_OTF_CFG_47                  (0x6bc)

#define REG_E_PDA_OTF_CFG_48                  (0x6c0)
#define REG_E_PDA_OTF_CFG_49                  (0x6c4)
#define REG_E_PDA_OTF_CFG_50                  (0x6c8)
#define REG_E_PDA_OTF_CFG_51                  (0x6cc)

#define REG_E_PDA_OTF_CFG_52                  (0x6d0)
#define REG_E_PDA_OTF_CFG_53                  (0x6d4)
#define REG_E_PDA_OTF_CFG_54                  (0x6d8)
#define REG_E_PDA_OTF_CFG_55                  (0x6dc)

#define REG_E_PDA_OTF_CFG_56                  (0x6e0)
#define REG_E_PDA_OTF_CFG_57                  (0x6e4)
#define REG_E_PDA_OTF_CFG_58                  (0x6e8)
#define REG_E_PDA_OTF_CFG_59                  (0x6ec)

#define REG_E_PDA_OTF_CFG_60                  (0x6f0)
#define REG_E_PDA_OTF_CFG_61                  (0x6f4)
#define REG_E_PDA_OTF_CFG_62                  (0x6f8)
#define REG_E_PDA_OTF_CFG_63                  (0x6fc)

#define REG_E_PDA_OTF_CFG_64                  (0x700)
#define REG_E_PDA_OTF_CFG_65                  (0x704)
#define REG_E_PDA_OTF_CFG_66                  (0x708)
#define REG_E_PDA_OTF_CFG_67                  (0x70c)

#define REG_E_PDA_OTF_CFG_68                  (0x710)
#define REG_E_PDA_OTF_CFG_69                  (0x714)
#define REG_E_PDA_OTF_CFG_70                  (0x718)
#define REG_E_PDA_OTF_CFG_71                  (0x71c)

#define REG_E_PDA_OTF_CFG_72                  (0x720)
#define REG_E_PDA_OTF_CFG_73                  (0x724)
#define REG_E_PDA_OTF_CFG_74                  (0x728)
#define REG_E_PDA_OTF_CFG_75                  (0x72c)

#define REG_E_PDA_OTF_CFG_76                  (0x730)
#define REG_E_PDA_OTF_CFG_77                  (0x734)
#define REG_E_PDA_OTF_CFG_78                  (0x738)
#define REG_E_PDA_OTF_CFG_79                  (0x73c)

#define REG_E_PDA_OTF_CFG_80                  (0x740)
#define REG_E_PDA_OTF_CFG_81                  (0x744)
#define REG_E_PDA_OTF_CFG_82                  (0x748)
#define REG_E_PDA_OTF_CFG_83                  (0x74c)

#define REG_E_PDA_OTF_CFG_84                  (0x750)
#define REG_E_PDA_OTF_CFG_85                  (0x754)
#define REG_E_PDA_OTF_CFG_86                  (0x758)
#define REG_E_PDA_OTF_CFG_87                  (0x75c)

#define REG_E_PDA_OTF_CFG_88                  (0x760)
#define REG_E_PDA_OTF_CFG_89                  (0x764)
#define REG_E_PDA_OTF_CFG_90                  (0x768)
#define REG_E_PDA_OTF_CFG_91                  (0x76c)

#define REG_E_PDA_OTF_CFG_92                  (0x770)
#define REG_E_PDA_OTF_CFG_93                  (0x774)
#define REG_E_PDA_OTF_CFG_94                  (0x778)
#define REG_E_PDA_OTF_CFG_95                  (0x77c)

#define REG_E_PDA_OTF_CFG_96                  (0x780)
#define REG_E_PDA_OTF_CFG_97                  (0x784)
#define REG_E_PDA_OTF_CFG_98                  (0x788)
#define REG_E_PDA_OTF_CFG_99                  (0x78c)

#define REG_E_PDA_OTF_CFG_100                 (0x790)
#define REG_E_PDA_OTF_CFG_101                 (0x794)
#define REG_E_PDA_OTF_CFG_102                 (0x798)
#define REG_E_PDA_OTF_CFG_103                 (0x79c)

#define REG_E_PDA_OTF_CFG_104                 (0x7a0)
#define REG_E_PDA_OTF_CFG_105                 (0x7a4)
#define REG_E_PDA_OTF_CFG_106                 (0x7a8)
#define REG_E_PDA_OTF_CFG_107                 (0x7ac)

#define REG_E_PDA_OTF_CFG_108                 (0x7b0)
#define REG_E_PDA_OTF_CFG_109                 (0x7b4)
#define REG_E_PDA_OTF_CFG_110                 (0x7b8)
#define REG_E_PDA_OTF_CFG_111                 (0x7bc)

#define REG_E_PDA_OTF_CFG_112                 (0x7c0)
#define REG_E_PDA_OTF_CFG_113                 (0x7c4)
#define REG_E_PDA_OTF_CFG_114                 (0x7c8)

#define REG_E_PDA_OTF_PDAI_P1_BASE_ADDR       (0x7cc)
#define REG_E_PDA_OTF_PDATI_P1_BASE_ADDR      (0x7d0)
#define REG_E_PDA_OTF_PDAI_P2_BASE_ADDR       (0x7d4)
#define REG_E_PDA_OTF_PDATI_P2_BASE_ADDR      (0x7d8)

#define REG_E_PDA_OTF_PDAI_STRIDE             (0x7dc)
#define REG_E_PDA_OTF_PDAI_P1_CON0            (0x7E0)
#define REG_E_PDA_OTF_PDAI_P1_CON1            (0x7E4)
#define REG_E_PDA_OTF_PDAI_P1_CON2            (0x7E8)
#define REG_E_PDA_OTF_PDAI_P1_CON3            (0x7Ec)
#define REG_E_PDA_OTF_PDAI_P1_CON4            (0x7F0)
#define REG_E_PDA_OTF_PDATI_P1_CON0           (0x7F4)
#define REG_E_PDA_OTF_PDATI_P1_CON1           (0x7F8)
#define REG_E_PDA_OTF_PDATI_P1_CON2           (0x7Fc)
#define REG_E_PDA_OTF_PDATI_P1_CON3           (0x800)
#define REG_E_PDA_OTF_PDATI_P1_CON4           (0x804)
#define REG_E_PDA_OTF_PDAI_P2_CON0            (0x808)
#define REG_E_PDA_OTF_PDAI_P2_CON1            (0x80c)
#define REG_E_PDA_OTF_PDAI_P2_CON2            (0x810)
#define REG_E_PDA_OTF_PDAI_P2_CON3            (0x814)
#define REG_E_PDA_OTF_PDAI_P2_CON4            (0x818)
#define REG_E_PDA_OTF_PDATI_P2_CON0           (0x81c)
#define REG_E_PDA_OTF_PDATI_P2_CON1           (0x820)
#define REG_E_PDA_OTF_PDATI_P2_CON2           (0x824)
#define REG_E_PDA_OTF_PDATI_P2_CON3           (0x828)
#define REG_E_PDA_OTF_PDATI_P2_CON4           (0x82c)

#define REG_E_PDA_OTF_PDAO_P1_BASE_ADDR      (0x830)

#define REG_E_PDA_OTF_PDAO_P1_XSIZE           (0x834)
#define REG_E_PDA_OTF_PDAO_P1_CON0            (0x838)
#define REG_E_PDA_OTF_PDAO_P1_CON1            (0x83c)
#define REG_E_PDA_OTF_PDAO_P1_CON2            (0x840)
#define REG_E_PDA_OTF_PDAO_P1_CON3            (0x844)
#define REG_E_PDA_OTF_PDAO_P1_CON4            (0x848)
#define REG_E_PDA_OTF_PDA_DMA_EN              (0x84c)
#define REG_E_PDA_OTF_PDA_DMA_RST_TRIG        (0x850)
#define REG_E_PDA_OTF_PDA_DMA_TOP             (0x854)
#define REG_E_PDA_OTF_PDA_SECURE              (0x858)
#define REG_E_PDA_OTF_PDA_DCM_DIS             (0x85c)
#define REG_E_PDA_OTF_PDAI_P1_ERR_STAT_EN     (0x860)
#define REG_E_PDA_OTF_PDATI_P1_ERR_STAT_EN    (0x864)
#define REG_E_PDA_OTF_PDAI_P2_ERR_STAT_EN     (0x868)
#define REG_E_PDA_OTF_PDATI_P2_ERR_STAT_EN    (0x86c)
#define REG_E_PDA_OTF_PDAO_P1_ERR_STAT_EN     (0x870)
#define REG_E_PDA_OTF_PDA_ERR_STAT_EN         (0x874)

/* ERROR Status */
#define REG_E_PDA_OTF_PDA_ERR_STAT            (0x878)
#define PDA_OTF_PDA_DONE_ST                     BIT(0)
#define PDA_OTF_PDA_HANG_ST                     BIT(1)
#define PDA_OTF_PDA_ERR_STAT_RESERVED2          BIT(2)
#define PDA_OTF_PDA_ERR_STAT_RESERVED3          BIT(3)
#define PDA_OTF_DCIF_SOF_ST                     BIT(5)

#define REG_E_PDA_OTF_PDA_TOP_CTL             (0x87c)
#define REG_E_PDA_OTF_PDA_IRQ_TRIG_EN         (0x880)

#define REG_E_PDA_OTF_PDAI_P1_BASE_ADDR_MSB   (0x884)
#define REG_E_PDA_OTF_PDATI_P1_BASE_ADDR_MSB  (0x888)
#define REG_E_PDA_OTF_PDAI_P2_BASE_ADDR_MSB   (0x88c)
#define REG_E_PDA_OTF_PDATI_P2_BASE_ADDR_MSB  (0x890)
#define REG_E_PDA_OTF_PDAO_P1_BASE_ADDR_MSB   (0x894)

#define REG_E_PDA_OTF_PDA_P1_AXSLC            (0x8a0)
#define REG_E_PDA_OTF_PDA_P2_AXSLC            (0x8a4)
#define REG_E_PDA_OTF_PDAO_P1_AXSLC           (0x8a8)

#define REG_E_PDA_OTF_PACK_MODE               (0x8ac)
#define REG_E_PDA_OTF_DILATION_CFG            (0x8b0)

#define REG_E_PDA_OTF_PDA_SECURE_1            (0x8b4)
#define REG_E_PDA_OTF_DCIF_CTL                (0x8b8)

#define REG_E_PDA_OTF_PDA_DCIF_DEBUG_DATA0    (0x8c8)
#define REG_E_PDA_OTF_PDA_DCIF_DEBUG_DATA1    (0x8cc)
#define REG_E_PDA_OTF_PDA_DCIF_DEBUG_DATA2    (0x8d0)
#define REG_E_PDA_OTF_PDA_DCIF_DEBUG_DATA3    (0x8d4)
#define REG_E_PDA_OTF_PDA_DCIF_DEBUG_DATA4    (0x8d8)
#define REG_E_PDA_OTF_PDA_DCIF_DEBUG_DATA5    (0x8dc)
#define REG_E_PDA_OTF_PDA_DCIF_DEBUG_DATA6    (0x8e0)
#define REG_E_PDA_OTF_PDA_DCIF_DEBUG_DATA7    (0x8e4)
#define REG_E_PDA_OTF_PDA_DCIF_DEBUG_DATA8    (0x8e8)   //ISP66 new
#define REG_E_PDA_OTF_PDA_DCIF_DEBUG_DATA9    (0x8ec)   //ISP66 new

//ISP66 new
#define REG_E_PDA_OTF_PDA_DMA_RST             (0x8fc)
#define REG_E_PDA_OTF_PDAI_P1_ERR_STAT        (0x900)
#define REG_E_PDA_OTF_PDATI_P1_ERR_STAT       (0x904)
#define REG_E_PDA_OTF_PDAI_P2_ERR_STAT        (0x908)
#define REG_E_PDA_OTF_PDATI_P2_ERR_STAT       (0x90c)
#define REG_E_PDA_OTF_PDAO_P1_ERR_STAT        (0x910)
#define REG_E_PDA_OTF_PDA_IRQ_TRIG            (0x914)
#define REG_E_PDA_OTF_PDA_CID_CHK_INT_WCLR_EN (0x918)
#define REG_E_PDA_OTF_PDA_CID_CHK_INT_STATUSX (0x91c)

#endif	/* _MTK_CAM_PDA_REGS_H */
