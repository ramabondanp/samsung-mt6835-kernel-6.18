/* SPDX-License-Identifier: GPL-2.0
 *
 * Copyright (c) 2025 MediaTek Inc.
 */
#ifndef __ISP_SEC_PLATFORM_H__
#define __ISP_SEC_PLATFORM_H__

typedef unsigned int FIELD;
typedef unsigned int UINT32;

#ifdef BIT
#undef BIT
#define BIT(nr)	(1UL << (nr))
#endif

#define INNER_BASE      0x8000
// CAMSV
#define CAMSVCENTRAL_CID_CHK_SENINF                 0x01D4
#define CAMSVCENTRAL_CID_CHK_RAW_DCIF               0x01D8
#define CAMSVA_CENTRAL_ROOT_BASE                    0x3a699000
#define CAMSVB_CENTRAL_ROOT_BASE                    0x3a69a000
#define CAMSVC_CENTRAL_ROOT_BASE                    0x3a69b000
#define CAMSVCENTRAL_ROOT_CAMSV_CID                 0x4
#define CAMSVCENTRAL_ROOT_RAWA_CID                  0x34
#define CAMSV_DMA_SHIFT                             0x100
#define REG_CAMSV_DMATOP_DMA_DEBUG_SEL			    0x0090
#define REG_CAMSV_DMATOP_DMA_DEBUG_PORT			    0x0094
#define REG_CAMSV_DMATOP_DMA_DEBUG_PORT2		    0x009C
#define REG_CAMSV_DMATOP_DMA_DEBUG_PORT3		    0x00A0
#define REG_CAMSV_DMATOP_DMA_DEBUG_PORT4		    0x00A4
#define REG_CAMSV_DMATOP_DMA_DEBUG_PORT5		    0x00A8
#define REG_CAMSV_ERR_CCU_STATUS_EN		            0x034C
#define REG_CAMSV_ERR_CCU_STATUS		            0x0350

#define REG_FHG_FHG_SPARE_3                         0xFEC
#define REG_FRAME_IDX                               REG_FHG_FHG_SPARE_3

#define CAMSV_DMA_BASE                          0x3A600000
#define CAMSV_ENG_NUM                           6
#define CAMSV_TAG_IMG_START                     0
#define CAMSV_TAG_IMG_END                       8
#define CAMSV_ENG_OFFSET                        0x10000

#define QOF_CAM_TOP                        0x3a0a0000
#define QOF_CAM_TOP_QOF_TOP_CTL            0x0
#define QOF_CAM_TOP_ON_LOCK_1              BIT(21)
#define QOF_CAM_TOP_OFF_LOCK_1             BIT(22)
#define QOF_CAM_TOP_OUT_LOCK_1             BIT(23)
#define QOF_CAM_TOP_ON_LOCK_2              BIT(24)
#define QOF_CAM_TOP_OFF_LOCK_2             BIT(25)
#define QOF_CAM_TOP_OUT_LOCK_2             BIT(26)
#define QOF_CAM_TOP_ON_LOCK_3              BIT(27)
#define QOF_CAM_TOP_OFF_LOCK_3             BIT(28)
#define QOF_CAM_TOP_OUT_LOCK_3             BIT(29)

/*Offset*/
// RAWA_ROOT_BASE: 0x3A7D2000 | RAWB_ROOT_BASE  0x3A9D2000 | RAWC_ROOT_BASE  0x3ABD2000
#define CAMCTL_ROOT_CID                     0x0     //0x3A7D2000
#define CAMCTL_ROOT_STAT_PROT_EN            0x10    //0x3A7D2010
#define CAMCTL_ROOT_STAT_PROT_SIZE0         0x14    //0x3A7D2014
#define CAMCTL_ROOT_STAT_PROT_SIZE1         0x18    //0x3A7D2018
#define CAMCTL_ROOT_STAT_PROT_SIZE2         0x1C    //0x3A7D201C
#define CAMCTL_ROOT_RAW_SEL_SECURE_LOCK     0x38    //0x3A7D2038
// CAMCTL3_BASE  0x3A7F9000
#define CAMCTL3_ROOT_CID                    0x0     //0x3A7F9000
// CAMCTL2_BASE  0x3A812000
#define CAMCTL2_ROOT_CID                    0x0     //0x3A812000
#define CAMCTL2_ROOT_STAT_PROT_EN           0x10    //0x3A812010
#define CAMCTL2_ROOT_STAT_PROT_SIZE0        0x14    //0x3A812014
#define CAMCTL2_ROOT_STAT_PROT_SIZE1        0x18    //0x3A812018
#define CAMCTL2_ROOT_STAT_PROT_SIZE2        0x1C    //0x3A81201C
#define CAMCTL2_ROOT_STAT_PROT_SIZE3        0x20    //0x3A812020
#define CAMCTL2_ROOT_STAT_PROT_SIZE4        0x24    //0x3A812024
#define CAMCTL2_ROOT_STAT_PROT_SIZE5        0x28    //0x3A812028
#define CAMCTL2_ROOT_STAT_PROT_SIZE6        0x2C    //0x3A81202C
#define CAMCTL2_ROOT_STAT_PROT_SIZE7        0x30    //0x3A812030
// CAMCTL4_BASE  0x3A7F2000
#define CAMCTL4_ROOT_CID                    0x0     //0x3A7F2000
#define CAMCTL4_ROOT_STAT_PROT_EN           0x10    //0x3A7F2010
#define CAMCTL4_ROOT_STAT_PROT_SIZE0        0x14    //0x3A7F2014
// RAWA_ROOT_BASE: 0x3A7D3000
#define CAMRAWDMA_ROOT_SECURE_CTRL          0x1000  //0x3A7D3000
#define CAMRAWDMA_ROOT_DOMAIN_REGISTER_1    0x1008  //0x3A7D3008
#define CAMRAWDMA_ROOT_DOMAIN_REGISTER_2    0x100C  //0x3A7D300C
#define CAMRAWDMA_ROOT_DOMAIN_REGISTER_3    0x1010  //0x3A7D3010
#define CAMRAWDMA_ROOT_DOMAIN_REGISTER_4    0x1014  //0x3A7D3014
#define CAMRAWDMA_ROOT_DOMAIN_REGISTER_5    0x1018  //0x3A7D3018
#define CAMRAWDMA_ROOT_DOMAIN_REGISTER_6    0x101C  //0x3A7D301C
#define CAMRAWDMA_ROOT_DOMAIN_REGISTER_7    0x101C  //0x3A7D3020
#define CAMRAWDMA_ROOT_DOMAIN_REGISTER_10   0x102C  //0x3A7D302C
#define CAMRAWDMA_ROOT_DOMAIN_REGISTER_11   0x1030  //0x3A7D3030
#define CAMRAWDMA_ROOT_DOMAIN_REGISTER_12   0x1034  //0x3A7D3034
#define CAMRAWDMA_ROOT_DOMAIN_REGISTER_13   0x1038  //0x3A7D3038
#define CAMRAWDMA_ROOT_DOMAIN_REGISTER_14   0x103C  //0x3A7D303C
#define CAMRAWDMA_ROOT_SECURE_REGISTER_0    0x1044  //0x3A7D3044
#define CAMRAWDMA_ROOT_SECURE_REGISTER_1    0x1048  //0x3A7D3048
// YUVA_ROOT_BASE  0x3A813000
#define CAMYUVDMA_ROOT_SECURE_CTRL          0x1000  //0x3A813000
#define CAMYUVDMA_ROOT_DOMAIN_REGISTER_0    0x1004  //0x3A813004
#define CAMYUVDMA_ROOT_DOMAIN_REGISTER_1    0x1008  //0x3A813008
#define CAMYUVDMA_ROOT_DOMAIN_REGISTER_2    0x100C  //0x3A81300C
#define CAMYUVDMA_ROOT_DOMAIN_REGISTER_3    0x1010  //0x3A813010
#define CAMYUVDMA_ROOT_DOMAIN_REGISTER_4    0x1014  //0x3A813014
#define CAMYUVDMA_ROOT_DOMAIN_REGISTER_5    0x1018  //0x3A813018
#define CAMYUVDMA_ROOT_DOMAIN_REGISTER_6    0x101C  //0x3A81301C
#define CAMYUVDMA_ROOT_DOMAIN_REGISTER_7    0x1020  //0x3A813020
#define CAMYUVDMA_ROOT_DOMAIN_REGISTER_8    0x1024  //0x3A813024
#define CAMYUVDMA_ROOT_SECURE_REGISTER_0    0x1044  //0x3A813044
#define CAMYUVDMA_ROOT_SECURE_REGISTER_1    0x1048  //0x3A813048
// CQ_ROOT_BASE  0x3A7D3200
#define CQDMA_ROOT_SECURE_CTRL              0x1200  //0x3A7D3200
#define CQDMA_ROOT_DOMAIN_REGISTER_0        0x1204  //0x3A7D3204
#define CQDMA_ROOT_SECURE_REGISTER_0        0x1224  //0x3A7D3224
/* SLC */
#define CAMRAWDMATOP_ISC_GID9_REGISTER_2    0x28    //0x3a712028
#define CAMRAWDMATOP_ISC_GID9_REGISTER_3    0x2C    //0x3A71002C
#define CAMRAWDMATOP_AXSLC_REGISTER_1       0xF8    //0x3A7100F8
#define CAMRAWDMATOP_AXSLC_REGISTER_2       0xFC    //0x3A7100FC
#define CAMYUVDMATOP_ISC_GID9_REGISTER_1    0x24    //0x3A790024
#define CAMYUVDMATOP_ISC_GID9_REGISTER_2    0x28    //0x3A790028
#define CAMYUVDMATOP_ISC_GID9_REGISTER_3    0x2C    //0x3A79002C
#define CAMYUVDMATOP_ISC_GID9_REGISTER_5    0x34    //0x3A790034
#define CAMYUVDMATOP_AXSLC_REGISTER_1       0xB4    //0x3A7900B4
#define CAMYUVDMATOP_AXSLC_REGISTER_2       0xB8    //0x3A7900B8
#define CAMYUVDMATOP_AXSLC_REGISTER_4       0xC0    //0x3A7900C0
// CAM CTL
#define CAMCTL_TIF_DL_EN                    0x250
#define CAMCTL_OTR_DL_EN                    0x254
#define CAMCTL2_TIF_DL_EN                   0x250
#define CAMCTL4_TIF_DL_EN                   0x250
#define CAMCTL5_TIF_DL_EN                   0x250
/*Offset end*/
/*Default value*/
#define CAMCTL_ROOT_CID_VALUE               0xE0E
#define CAMCTL3_ROOT_CID_VALUE              0xE0E
#define CAMCTL2_ROOT_CID_VALUE              0xE0E
#define CAMCTL4_ROOT_CID_VALUE              0xE0E
#define CAMCTL_ROOT_PROT_VALUE              0x7
#define CAMCTL2_ROOT_PROT_VALUE             0x3F
#define CAMCTL4_ROOT_PROT_VALUE             0x3
#define RAW_ROOT_SECURE_CTRL_VALUE          0x9
#define YUV_ROOT_SECURE_CTRL_VALUE          0x9
#define CQ_ROOT_SECURE_CTRL_VALUE           0x9
#define RAW_SECURE_VALUE_0                  0x3f0
#define RAW_SECURE_VALUE_1                  0x7803
#define YUV_SECURE_VALUE_0                  0x7EFFF
#define RAW_DOMAIN_VALUE_1                  0x97979797
#define RAW_DOMAIN_VALUE_2                  0x9797
#define RAW_DOMAIN_VALUE_10                 0x9797
#define RAW_DOMAIN_VALUE_13                 0x97979797
#define YUV_DOMAIN_VALUE_0                  0x97979797
#define YUV_DOMAIN_VALUE_1                  0x97979797
#define YUV_DOMAIN_VALUE_2                  0x97979797
#define YUV_DOMAIN_VALUE_3                  0x97979700
#define YUV_DOMAIN_VALUE_4                  0x979797
#define CAMCTL_TIF_DL_EN_VALUE              0x7FEB
#define CAMCTL_OTR_DL_EN_VALUE              0x3C
#define CAMCTL2_TIF_DL_EN_VALUE             0x1F
#define CAMCTL4_TIF_DL_EN_VALUE             0x3
#define CAMCTL5_TIF_DL_EN_VALUE             0x3

#define CAMSV_ROOT_CID_VALUE                0xE
#define CAMSV_DMA_VALUE                     0x80000097

/*Default value end*/
typedef union {
        struct /* 0x3A7D2000 */ {
                FIELD CAMCTL_ROOT_INNER_CID                                       :  5;    /*  0.. 4, 0x0000001f */
                FIELD rsv_5                                                       :  3;    /*  5.. 7, 0x000000e0 */
                FIELD CAMCTL_ROOT_OUTER_CID                                       :  5;    /*  8..12, 0x00001f00 */
                FIELD rsv_13                                                      : 19;    /* 13..31, 0xffffe000 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMCTL_ROOT_CID;

typedef union {
        struct /* 0x3A7D2010 */ {
                FIELD CAMCTL_ROOT_TSFS_R2_STAT_PROT_EN                            :  1;    /*  0.. 0, 0x00000001 */
                FIELD CAMCTL_ROOT_FLK_R1_STAT_PROT_EN                             :  1;    /*  1.. 1, 0x00000002 */
                FIELD CAMCTL_ROOT_DFLK_R1_STAT_PROT_EN                            :  1;    /*  2.. 2, 0x00000004 */
                FIELD rsv_3                                                       : 29;    /*  3..31, 0xfffffff8 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMCTL_ROOT_STAT_PROT_EN;

typedef union {
        struct /* 0x3A7D2014 */ {
                FIELD CAMCTL_ROOT_TSFS_W_HSIZE                                    : 10;    /*  0.. 9, 0x000003ff */
                FIELD rsv_10                                                      :  6;    /* 10..15, 0x0000fc00 */
                FIELD CAMCTL_ROOT_TSFS_W_VSIZE                                    : 10;    /* 16..25, 0x03ff0000 */
                FIELD rsv_26                                                      :  6;    /* 26..31, 0xfc000000 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMCTL_ROOT_STAT_PROT_SIZE0;

typedef union {
        struct /* 0x3A7D2018 */ {
                FIELD CAMCTL_ROOT_FLK_SIZE_X                                      : 16;    /*  0..15, 0x0000ffff */
                FIELD CAMCTL_ROOT_FLK_SIZE_Y                                      : 16;    /* 16..31, 0xffff0000 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMCTL_ROOT_STAT_PROT_SIZE1;

typedef union {
        struct /* 0x3A7D201C */ {
                FIELD CAMCTL_ROOT_DFLK_BLK_SIZE_X                                 : 12;    /*  0..11, 0x00000fff */
                FIELD rsv_12                                                      : 20;    /* 12..31, 0xfffff000 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMCTL_ROOT_STAT_PROT_SIZE2;

typedef union {
        struct /* 0x3A7D2038 */ {
                FIELD CAMCTL_ROOT_RAW_SEL_SECURE_LOCK_EN                          :  1;    /*  0.. 0, 0x00000001 */
                FIELD rsv_1                                                       :  3;    /*  1.. 3, 0x0000000e */
                FIELD CAMCTL_ROOT_RAW_SEL_SECURE_LOCK_VALUE                       :  3;    /*  4.. 6, 0x00000070 */
                FIELD rsv_7                                                       : 25;    /*  7..31, 0xffffff80 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMCTL_ROOT_RAW_SEL_SECURE_LOCK;

typedef union {
        struct /* 0x3A7D3000 */ {
                FIELD CAMRAWDMA_ROOT_LSID                                         :  4;    /*  0.. 3, 0x0000000f */
                FIELD rsv_4                                                       : 12;    /*  4..15, 0x0000fff0 */
                FIELD CAMRAWDMA_ROOT_UID_SEL                                      :  1;    /* 16..16, 0x00010000 */
                FIELD rsv_17                                                      : 15;    /* 17..31, 0xfffe0000 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMRAWDMA_ROOT_SECURE_CTRL;

typedef union {
        struct /* 0x3A7D3008 */ {
                FIELD CAMRAWDMA_ROOT_RAWI_R2_GDOMAIN                              :  8;    /*  0.. 7, 0x000000ff */
                FIELD CAMRAWDMA_ROOT_UFDI_R2_GDOMAIN                              :  8;    /*  8..15, 0x0000ff00 */
                FIELD CAMRAWDMA_ROOT_RAWI_R3_GDOMAIN                              :  8;    /* 16..23, 0x00ff0000 */
                FIELD CAMRAWDMA_ROOT_UFDI_R3_GDOMAIN                              :  8;    /* 24..31, 0xff000000 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMRAWDMA_ROOT_DOMAIN_REGISTER_1;

typedef union {
        struct /* 0x3A7D300C */ {
                FIELD CAMRAWDMA_ROOT_RAWI_R5_GDOMAIN                              :  8;    /*  0.. 7, 0x000000ff */
                FIELD CAMRAWDMA_ROOT_UFDI_R5_GDOMAIN                              :  8;    /*  8..15, 0x0000ff00 */
                FIELD rsv_16                                                      : 16;    /* 16..31, 0xffff0000 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMRAWDMA_ROOT_DOMAIN_REGISTER_2;

typedef union {
        struct /* 0x3A7D3010 */ {
                FIELD CAMRAWDMA_ROOT_BPCI_R1_GDOMAIN                              :  8;    /*  0.. 7, 0x000000ff */
                FIELD CAMRAWDMA_ROOT_BPCI_R2_GDOMAIN                              :  8;    /*  8..15, 0x0000ff00 */
                FIELD CAMRAWDMA_ROOT_BPCI_R3_GDOMAIN                              :  8;    /* 16..23, 0x00ff0000 */
                FIELD CAMRAWDMA_ROOT_FPRI_R1_GDOMAIN                              :  8;    /* 24..31, 0xff000000 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMRAWDMA_ROOT_DOMAIN_REGISTER_3;

typedef union {
        struct /* 0x3A7D3014 */ {
                FIELD CAMRAWDMA_ROOT_LSCI_R1_GDOMAIN                              :  8;    /*  0.. 7, 0x000000ff */
                FIELD CAMRAWDMA_ROOT_PDI_R1_GDOMAIN                               :  8;    /*  8..15, 0x0000ff00 */
                FIELD rsv_16                                                      : 16;    /* 16..31, 0xffff0000 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMRAWDMA_ROOT_DOMAIN_REGISTER_4;

typedef union {
        struct /* 0x3A7D3018 */ {
                FIELD CAMRAWDMA_ROOT_AEI_R1_GDOMAIN                               :  8;    /*  0.. 7, 0x000000ff */
                FIELD CAMRAWDMA_ROOT_AEHI_R1_GDOMAIN                              :  8;    /*  8..15, 0x0000ff00 */
                FIELD CAMRAWDMA_ROOT_AEDI_R1_GDOMAIN                              :  8;    /* 16..23, 0x00ff0000 */
                FIELD CAMRAWDMA_ROOT_GRMGI_R1_GDOMAIN                             :  8;    /* 24..31, 0xff000000 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMRAWDMA_ROOT_DOMAIN_REGISTER_5;

typedef union {
        struct /* 0x3A7D301C */ {
                FIELD CAMRAWDMA_ROOT_LTMSCTI_R1_GDOMAIN                           :  8;    /*  0.. 7, 0x000000ff */
                FIELD CAMRAWDMA_ROOT_LTMSTI_R1_GDOMAIN                            :  8;    /*  8..15, 0x0000ff00 */
                FIELD CAMRAWDMA_ROOT_LTMSTI_R2_GDOMAIN                            :  8;    /* 16..23, 0x00ff0000 */
                FIELD CAMRAWDMA_ROOT_CACI_R1_GDOMAIN                              :  8;    /* 24..31, 0xff000000 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMRAWDMA_ROOT_DOMAIN_REGISTER_6;

typedef union {
        struct /* 0x3A7D3020 */ {
                FIELD CAMRAWDMA_ROOT_MLSCI_R1_GDOMAIN                             :  8;    /*  0.. 7, 0x000000ff */
                FIELD CAMRAWDMA_ROOT_TCYSI_R1_GDOMAIN                             :  8;    /*  8..15, 0x0000ff00 */
                FIELD CAMRAWDMA_ROOT_STATDISI_R1_GDOMAIN                          :  8;    /* 16..23, 0x00ff0000 */
                FIELD CAMRAWDMA_ROOT_FAEHI_R1_GDOMAIN                             :  8;    /* 24..31, 0xff000000 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMRAWDMA_ROOT_DOMAIN_REGISTER_7;

typedef union {
        struct /* 0x3A7D302C */ {
                FIELD CAMRAWDMA_ROOT_IMGO_R1_GDOMAIN                              :  8;    /*  0.. 7, 0x000000ff */
                FIELD CAMRAWDMA_ROOT_UFEO_R1_GDOMAIN                              :  8;    /*  8..15, 0x0000ff00 */
                FIELD CAMRAWDMA_ROOT_MGGMO_R1_GDOMAIN                             :  8;    /* 16..23, 0x00ff0000 */
                FIELD rsv_24                                                      :  8;    /* 24..31, 0xff000000 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMRAWDMA_ROOT_DOMAIN_REGISTER_10;

typedef union {
        struct /* 0x3A7D3030 */ {
                FIELD CAMRAWDMA_ROOT_PDO_R1_GDOMAIN                               :  8;    /*  0.. 7, 0x000000ff */
                FIELD CAMRAWDMA_ROOT_FHO_R1_GDOMAIN                               :  8;    /*  8..15, 0x0000ff00 */
                FIELD CAMRAWDMA_ROOT_FLKO_R1_GDOMAIN                              :  8;    /* 16..23, 0x00ff0000 */
                FIELD CAMRAWDMA_ROOT_DFLKO_R1_GDOMAIN                             :  8;    /* 24..31, 0xff000000 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMRAWDMA_ROOT_DOMAIN_REGISTER_11;

typedef union {
        struct /* 0x3A7D3034 */ {
                FIELD CAMRAWDMA_ROOT_DFLKBO_R1_GDOMAIN                            :  8;    /*  0.. 7, 0x000000ff */
                FIELD CAMRAWDMA_ROOT_TSFSO_R2_GDOMAIN                             :  8;    /*  8..15, 0x0000ff00 */
                FIELD CAMRAWDMA_ROOT_TSFSO_R3_GDOMAIN                             :  8;    /* 16..23, 0x00ff0000 */
                FIELD CAMRAWDMA_ROOT_TSFSO_R4_GDOMAIN                             :  8;    /* 24..31, 0xff000000 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMRAWDMA_ROOT_DOMAIN_REGISTER_12;

typedef union {
        struct /* 0x3A7D3038 */ {
                FIELD CAMRAWDMA_ROOT_DRZB2NO_R1_GDOMAIN                           :  8;    /*  0.. 7, 0x000000ff */
                FIELD CAMRAWDMA_ROOT_DRZB2NBO_R1_GDOMAIN                          :  8;    /*  8..15, 0x0000ff00 */
                FIELD CAMRAWDMA_ROOT_DRZB2NCO_R1_GDOMAIN                          :  8;    /* 16..23, 0x00ff0000 */
                FIELD CAMRAWDMA_ROOT_DRZB2NDO_R1_GDOMAIN                          :  8;    /* 24..31, 0xff000000 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMRAWDMA_ROOT_DOMAIN_REGISTER_13;

typedef union {
        struct /* 0x3A7D303C */ {
                FIELD CAMRAWDMA_ROOT_STATCOLO_R1_GDOMAIN                          :  8;    /*  0.. 7, 0x000000ff */
                FIELD CAMRAWDMA_ROOT_FAEHO_R1_GDOMAIN                             :  8;    /*  8..15, 0x0000ff00 */
                FIELD rsv_16                                                      : 16;    /* 16..31, 0xffff0000 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMRAWDMA_ROOT_DOMAIN_REGISTER_14;

typedef union {
        struct /* 0x3A7D3044 */ {
                FIELD rsv_0                                                       :  4;    /*  0.. 3, 0x0000000f */
                FIELD CAMRAWDMA_ROOT_RAWI_R2_GSECURE                              :  1;    /*  4.. 4, 0x00000010 */
                FIELD CAMRAWDMA_ROOT_UFDI_R2_GSECURE                              :  1;    /*  5.. 5, 0x00000020 */
                FIELD CAMRAWDMA_ROOT_RAWI_R3_GSECURE                              :  1;    /*  6.. 6, 0x00000040 */
                FIELD CAMRAWDMA_ROOT_UFDI_R3_GSECURE                              :  1;    /*  7.. 7, 0x00000080 */
                FIELD CAMRAWDMA_ROOT_RAWI_R5_GSECURE                              :  1;    /*  8.. 8, 0x00000100 */
                FIELD CAMRAWDMA_ROOT_UFDI_R5_GSECURE                              :  1;    /*  9.. 9, 0x00000200 */
                FIELD CAMRAWDMA_ROOT_BPCI_R1_GSECURE                              :  1;    /* 10..10, 0x00000400 */
                FIELD CAMRAWDMA_ROOT_BPCI_R2_GSECURE                              :  1;    /* 11..11, 0x00000800 */
                FIELD CAMRAWDMA_ROOT_BPCI_R3_GSECURE                              :  1;    /* 12..12, 0x00001000 */
                FIELD CAMRAWDMA_ROOT_FPRI_R1_GSECURE                              :  1;    /* 13..13, 0x00002000 */
                FIELD CAMRAWDMA_ROOT_LSCI_R1_GSECURE                              :  1;    /* 14..14, 0x00004000 */
                FIELD CAMRAWDMA_ROOT_PDI_R1_GSECURE                               :  1;    /* 15..15, 0x00008000 */
                FIELD CAMRAWDMA_ROOT_AEI_R1_GSECURE                               :  1;    /* 16..16, 0x00010000 */
                FIELD CAMRAWDMA_ROOT_AEHI_R1_GSECURE                              :  1;    /* 17..17, 0x00020000 */
                FIELD CAMRAWDMA_ROOT_AEDI_R1_GSECURE                              :  1;    /* 18..18, 0x00040000 */
                FIELD CAMRAWDMA_ROOT_GRMGI_R1_GSECURE                             :  1;    /* 19..19, 0x00080000 */
                FIELD CAMRAWDMA_ROOT_LTMSCTI_R1_GSECURE                           :  1;    /* 20..20, 0x00100000 */
                FIELD CAMRAWDMA_ROOT_LTMSTI_R1_GSECURE                            :  1;    /* 21..21, 0x00200000 */
                FIELD CAMRAWDMA_ROOT_LTMSTI_R2_GSECURE                            :  1;    /* 22..22, 0x00400000 */
                FIELD CAMRAWDMA_ROOT_CACI_R1_GSECURE                              :  1;    /* 23..23, 0x00800000 */
                FIELD CAMRAWDMA_ROOT_MLSCI_R1_GSECURE                             :  1;    /* 24..24, 0x01000000 */
                FIELD CAMRAWDMA_ROOT_TCYSI_R1_GSECURE                             :  1;    /* 25..25, 0x02000000 */
                FIELD CAMRAWDMA_ROOT_STATDISI_R1_GSECURE                          :  1;    /* 26..26, 0x04000000 */
                FIELD CAMRAWDMA_ROOT_FAEHI_R1_GSECURE                             :  1;    /* 27..27, 0x08000000 */
                FIELD rsv_28                                                      :  4;    /* 28..31, 0xf0000000 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMRAWDMA_ROOT_SECURE_REGISTER_0;

typedef union {
        struct /* 0x3A7D3048 */ {
                FIELD CAMRAWDMA_ROOT_IMGO_R1_GSECURE                              :  1;    /*  0.. 0, 0x00000001 */
                FIELD CAMRAWDMA_ROOT_UFEO_R1_GSECURE                              :  1;    /*  1.. 1, 0x00000002 */
                FIELD CAMRAWDMA_ROOT_MGGMO_R1_GSECURE                             :  1;    /*  2.. 2, 0x00000004 */
                FIELD CAMRAWDMA_ROOT_PDO_R1_GSECURE                               :  1;    /*  3.. 3, 0x00000008 */
                FIELD CAMRAWDMA_ROOT_FHO_R1_GSECURE                               :  1;    /*  4.. 4, 0x00000010 */
                FIELD CAMRAWDMA_ROOT_FLKO_R1_GSECURE                              :  1;    /*  5.. 5, 0x00000020 */
                FIELD CAMRAWDMA_ROOT_DFLKO_R1_GSECURE                             :  1;    /*  6.. 6, 0x00000040 */
                FIELD CAMRAWDMA_ROOT_DFLKBO_R1_GSECURE                            :  1;    /*  7.. 7, 0x00000080 */
                FIELD CAMRAWDMA_ROOT_TSFSO_R2_GSECURE                             :  1;    /*  8.. 8, 0x00000100 */
                FIELD CAMRAWDMA_ROOT_TSFSO_R3_GSECURE                             :  1;    /*  9.. 9, 0x00000200 */
                FIELD CAMRAWDMA_ROOT_TSFSO_R4_GSECURE                             :  1;    /* 10..10, 0x00000400 */
                FIELD CAMRAWDMA_ROOT_DRZB2NO_R1_GSECURE                           :  1;    /* 11..11, 0x00000800 */
                FIELD CAMRAWDMA_ROOT_DRZB2NBO_R1_GSECURE                          :  1;    /* 12..12, 0x00001000 */
                FIELD CAMRAWDMA_ROOT_DRZB2NCO_R1_GSECURE                          :  1;    /* 13..13, 0x00002000 */
                FIELD CAMRAWDMA_ROOT_DRZB2NDO_R1_GSECURE                          :  1;    /* 14..14, 0x00004000 */
                FIELD CAMRAWDMA_ROOT_STATCOLO_R1_GSECURE                          :  1;    /* 15..15, 0x00008000 */
                FIELD CAMRAWDMA_ROOT_FAEHO_R1_GSECURE                             :  1;    /* 16..16, 0x00010000 */
                FIELD rsv_17                                                      : 15;    /* 17..31, 0xfffe0000 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMRAWDMA_ROOT_SECURE_REGISTER_1;

typedef union {
        struct /* 0x3A7D3200 */ {
                FIELD CQDMA_ROOT_LSID                                             :  4;    /*  0.. 3, 0x0000000f */
                FIELD rsv_4                                                       : 12;    /*  4..15, 0x0000fff0 */
                FIELD CQDMA_ROOT_UID_SEL                                          :  1;    /* 16..16, 0x00010000 */
                FIELD rsv_17                                                      : 15;    /* 17..31, 0xfffe0000 */
        } Bits;
        UINT32 Raw;
} REG_R_CQDMA_ROOT_SECURE_CTRL;

typedef union {
        struct /* 0x3A7D3204 */ {
                FIELD CQDMA_ROOT_CQI_E1_GDOMAIN                                   :  8;    /*  0.. 7, 0x000000ff */
                FIELD CQDMA_ROOT_CQI_E2_GDOMAIN                                   :  8;    /*  8..15, 0x0000ff00 */
                FIELD CQDMA_ROOT_CQI_E3_GDOMAIN                                   :  8;    /* 16..23, 0x00ff0000 */
                FIELD CQDMA_ROOT_CQI_E4_GDOMAIN                                   :  8;    /* 24..31, 0xff000000 */
        } Bits;
        UINT32 Raw;
} REG_R_CQDMA_ROOT_DOMAIN_REGISTER_0;

typedef union {
        struct /* 0x3A7D3224 */ {
                FIELD CQDMA_ROOT_CQI_E1_GSECURE                                   :  1;    /*  0.. 0, 0x00000001 */
                FIELD CQDMA_ROOT_CQI_E2_GSECURE                                   :  1;    /*  1.. 1, 0x00000002 */
                FIELD CQDMA_ROOT_CQI_E3_GSECURE                                   :  1;    /*  2.. 2, 0x00000004 */
                FIELD CQDMA_ROOT_CQI_E4_GSECURE                                   :  1;    /*  3.. 3, 0x00000008 */
                FIELD rsv_4                                                       : 28;    /*  4..31, 0xfffffff0 */
        } Bits;
        UINT32 Raw;
} REG_R_CQDMA_ROOT_SECURE_REGISTER_0;

typedef union {
        struct /* 0x3A7F2000 */ {
                FIELD CAMCTL4_ROOT_INNER_CID                                      :  5;    /*  0.. 4, 0x0000001f */
                FIELD rsv_5                                                       :  3;    /*  5.. 7, 0x000000e0 */
                FIELD CAMCTL4_ROOT_OUTER_CID                                      :  5;    /*  8..12, 0x00001f00 */
                FIELD rsv_13                                                      : 19;    /* 13..31, 0xffffe000 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMCTL4_ROOT_CID;

typedef union {
        struct /* 0x3A7F2010 */ {
                FIELD CAMCTL4_ROOT_TSFS_R3_STAT_PROT_EN                           :  1;    /*  0.. 0, 0x00000001 */
                FIELD CAMCTL4_ROOT_TSFS_R4_STAT_PROT_EN                           :  1;    /*  1.. 1, 0x00000002 */
                FIELD rsv_2                                                       : 30;    /*  2..31, 0xfffffffc */
        } Bits;
        UINT32 Raw;
} REG_R_CAMCTL4_ROOT_STAT_PROT_EN;

typedef union {
        struct /* 0x3A7F2014 */ {
                FIELD CAMCTL4_ROOT_TSFS_W_HSIZE                                   : 10;    /*  0.. 9, 0x000003ff */
                FIELD rsv_10                                                      :  6;    /* 10..15, 0x0000fc00 */
                FIELD CAMCTL4_ROOT_TSFS_W_VSIZE                                   : 10;    /* 16..25, 0x03ff0000 */
                FIELD rsv_26                                                      :  6;    /* 26..31, 0xfc000000 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMCTL4_ROOT_STAT_PROT_SIZE0;

typedef union {
        struct /* 0x3A7F9000 */ {
                FIELD CAMCTL3_ROOT_INNER_CID                                      :  5;    /*  0.. 4, 0x0000001f */
                FIELD rsv_5                                                       :  3;    /*  5.. 7, 0x000000e0 */
                FIELD CAMCTL3_ROOT_OUTER_CID                                      :  5;    /*  8..12, 0x00001f00 */
                FIELD rsv_13                                                      : 19;    /* 13..31, 0xffffe000 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMCTL3_ROOT_CID;

typedef union {
        struct /* 0x3A812000 */ {
                FIELD CAMCTL2_ROOT_INNER_cid                                      :  5;    /*  0.. 4, 0x0000001f */
                FIELD rsv_5                                                       :  3;    /*  5.. 7, 0x000000e0 */
                FIELD CAMCTL2_ROOT_OUTER_cid                                      :  5;    /*  8..12, 0x00001f00 */
                FIELD rsv_13                                                      : 19;    /* 13..31, 0xffffe000 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMCTL2_ROOT_CID;

typedef union {
        struct /* 0x3A812010 */ {
                FIELD CAMCTL2_ROOT_tcys_r1_stat_prot_en                           :  1;    /*  0.. 0, 0x00000001 */
                FIELD CAMCTL2_ROOT_ltms_r1_stat_prot_en                           :  1;    /*  1.. 1, 0x00000002 */
                FIELD CAMCTL2_ROOT_aestat_r1_stat_prot_en                         :  1;    /*  2.. 2, 0x00000004 */
                FIELD CAMCTL2_ROOT_awb_r1_stat_prot_en                            :  1;    /*  3.. 3, 0x00000008 */
                FIELD CAMCTL2_ROOT_af_r1_stat_prot_en                             :  1;    /*  4.. 4, 0x00000010 */
                FIELD CAMCTL2_ROOT_tsfs_r1_stat_prot_en                           :  1;    /*  5.. 5, 0x00000020 */
                FIELD rsv_6                                                       : 26;    /*  6..31, 0xffffffc0 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMCTL2_ROOT_STAT_PROT_EN;

typedef union {
        struct /* 0x3A812014 */ {
                FIELD CAMCTL2_ROOT_tcys_w_hsize                                   : 14;    /*  0..13, 0x00003fff */
                FIELD rsv_14                                                      :  2;    /* 14..15, 0x0000c000 */
                FIELD CAMCTL2_ROOT_tcys_w_vsize                                   : 14;    /* 16..29, 0x3fff0000 */
                FIELD rsv_30                                                      :  2;    /* 30..31, 0xc0000000 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMCTL2_ROOT_STAT_PROT_SIZE0;

typedef union {
        struct /* 0x3A812018 */ {
                FIELD CAMCTL2_ROOT_ltms_blk_width                                 : 16;    /*  0..15, 0x0000ffff */
                FIELD CAMCTL2_ROOT_ltms_blk_height                                : 16;    /* 16..31, 0xffff0000 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMCTL2_ROOT_STAT_PROT_SIZE1;

typedef union {
        struct /* 0x3A81201C */ {
                FIELD CAMCTL2_ROOT_ltms_glbhist_win_x                             : 16;    /*  0..15, 0x0000ffff */
                FIELD CAMCTL2_ROOT_ltms_glbhist_win_y                             : 16;    /* 16..31, 0xffff0000 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMCTL2_ROOT_STAT_PROT_SIZE2;

typedef union {
        struct /* 0x3A812020 */ {
                FIELD CAMCTL2_ROOT_aestat_pix_x                                   : 13;    /*  0..12, 0x00001fff */
                FIELD rsv_13                                                      :  3;    /* 13..15, 0x0000e000 */
                FIELD CAMCTL2_ROOT_aestat_pix_y                                   : 13;    /* 16..28, 0x1fff0000 */
                FIELD rsv_29                                                      :  3;    /* 29..31, 0xe0000000 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMCTL2_ROOT_STAT_PROT_SIZE3;

typedef union {
        struct /* 0x3A812024 */ {
                FIELD CAMCTL2_ROOT_aestat_w_hsize                                 : 14;    /*  0..13, 0x00003fff */
                FIELD rsv_14                                                      :  2;    /* 14..15, 0x0000c000 */
                FIELD CAMCTL2_ROOT_aestat_w_vsize                                 : 14;    /* 16..29, 0x3fff0000 */
                FIELD rsv_30                                                      :  2;    /* 30..31, 0xc0000000 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMCTL2_ROOT_STAT_PROT_SIZE4;

typedef union {
        struct /* 0x3A812028 */ {
                FIELD CAMCTL2_ROOT_awb_w_hsize                                    : 14;    /*  0..13, 0x00003fff */
                FIELD rsv_14                                                      :  2;    /* 14..15, 0x0000c000 */
                FIELD CAMCTL2_ROOT_awb_w_vsize                                    : 14;    /* 16..29, 0x3fff0000 */
                FIELD rsv_30                                                      :  2;    /* 30..31, 0xc0000000 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMCTL2_ROOT_STAT_PROT_SIZE5;

typedef union {
        struct /* 0x3A81202C */ {
                FIELD CAMCTL2_ROOT_af_blk_xsize                                   :  6;    /*  0.. 5, 0x0000003f */
                FIELD rsv_6                                                       : 10;    /*  6..15, 0x0000ffc0 */
                FIELD CAMCTL2_ROOT_af_blk_ysize                                   :  7;    /* 16..22, 0x007f0000 */
                FIELD rsv_23                                                      :  9;    /* 23..31, 0xff800000 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMCTL2_ROOT_STAT_PROT_SIZE6;

typedef union {
        struct /* 0x3A812030 */ {
                FIELD CAMCTL2_ROOT_tsfs_w_hsize                                   : 10;    /*  0.. 9, 0x000003ff */
                FIELD rsv_10                                                      :  6;    /* 10..15, 0x0000fc00 */
                FIELD CAMCTL2_ROOT_tsfs_w_vsize                                   : 10;    /* 16..25, 0x03ff0000 */
                FIELD rsv_26                                                      :  6;    /* 26..31, 0xfc000000 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMCTL2_ROOT_STAT_PROT_SIZE7;

typedef union {
        struct /* 0x3A813000 */ {
                FIELD CAMYUVDMA_ROOT_LSID                                         :  4;    /*  0.. 3, 0x0000000f */
                FIELD rsv_4                                                       : 12;    /*  4..15, 0x0000fff0 */
                FIELD CAMYUVDMA_ROOT_UID_SEL                                      :  1;    /* 16..16, 0x00010000 */
                FIELD rsv_17                                                      : 15;    /* 17..31, 0xfffe0000 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMYUVDMA_ROOT_SECURE_CTRL;

typedef union {
        struct /* 0x3A813004 */ {
                FIELD CAMYUVDMA_ROOT_YUVO_R1_GDOMAIN                              :  8;    /*  0.. 7, 0x000000ff */
                FIELD CAMYUVDMA_ROOT_YUVBO_R1_GDOMAIN                             :  8;    /*  8..15, 0x0000ff00 */
                FIELD CAMYUVDMA_ROOT_YUVCO_R1_GDOMAIN                             :  8;    /* 16..23, 0x00ff0000 */
                FIELD CAMYUVDMA_ROOT_YUVDO_R1_GDOMAIN                             :  8;    /* 24..31, 0xff000000 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMYUVDMA_ROOT_DOMAIN_REGISTER_0;

typedef union {
        struct /* 0x3A813008 */ {
                FIELD CAMYUVDMA_ROOT_YUVO_R3_GDOMAIN                              :  8;    /*  0.. 7, 0x000000ff */
                FIELD CAMYUVDMA_ROOT_YUVBO_R3_GDOMAIN                             :  8;    /*  8..15, 0x0000ff00 */
                FIELD CAMYUVDMA_ROOT_YUVCO_R3_GDOMAIN                             :  8;    /* 16..23, 0x00ff0000 */
                FIELD CAMYUVDMA_ROOT_YUVDO_R3_GDOMAIN                             :  8;    /* 24..31, 0xff000000 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMYUVDMA_ROOT_DOMAIN_REGISTER_1;

typedef union {
        struct /* 0x3A81300C */ {
                FIELD CAMYUVDMA_ROOT_YUVO_R2_GDOMAIN                              :  8;    /*  0.. 7, 0x000000ff */
                FIELD CAMYUVDMA_ROOT_YUVBO_R2_GDOMAIN                             :  8;    /*  8..15, 0x0000ff00 */
                FIELD CAMYUVDMA_ROOT_YUVO_R4_GDOMAIN                              :  8;    /* 16..23, 0x00ff0000 */
                FIELD CAMYUVDMA_ROOT_YUVBO_R4_GDOMAIN                             :  8;    /* 24..31, 0xff000000 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMYUVDMA_ROOT_DOMAIN_REGISTER_2;

typedef union {
        struct /* 0x3A813010 */ {
                FIELD CAMYUVDMA_ROOT_TCYSO_R1_GDOMAIN                             :  8;    /*  0.. 7, 0x000000ff */
                FIELD CAMYUVDMA_ROOT_RZH1N2TO_R2_GDOMAIN                          :  8;    /*  8..15, 0x0000ff00 */
                FIELD CAMYUVDMA_ROOT_DRZH2NO_R1_GDOMAIN                           :  8;    /* 16..23, 0x00ff0000 */
                FIELD CAMYUVDMA_ROOT_DRZH2NO_R8_GDOMAIN                           :  8;    /* 24..31, 0xff000000 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMYUVDMA_ROOT_DOMAIN_REGISTER_3;

typedef union {
        struct /* 0x3A813014 */ {
                FIELD CAMYUVDMA_ROOT_DRZS4NO_R3_GDOMAIN                           :  8;    /*  0.. 7, 0x000000ff */
                FIELD CAMYUVDMA_ROOT_DRZH1NO_R1_GDOMAIN                           :  8;    /*  8..15, 0x0000ff00 */
                FIELD CAMYUVDMA_ROOT_DRZH1NBO_R1_GDOMAIN                          :  8;    /* 16..23, 0x00ff0000 */
                FIELD CAMYUVDMA_ROOT_DRZH2NO_R13_GDOMAIN                          :  8;    /* 24..31, 0xff000000 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMYUVDMA_ROOT_DOMAIN_REGISTER_4;

typedef union {
        struct /* 0x3A813018 */ {
                FIELD CAMYUVDMA_ROOT_GMPO_R1_GDOMAIN                              :  8;    /*  0.. 7, 0x000000ff */
                FIELD CAMYUVDMA_ROOT_GRMGO_R1_GDOMAIN                             :  8;    /*  8..15, 0x0000ff00 */
                FIELD CAMYUVDMA_ROOT_LTMSBO_R1_GDOMAIN                            :  8;    /* 16..23, 0x00ff0000 */
                FIELD CAMYUVDMA_ROOT_LTMSGO_R1_GDOMAIN                            :  8;    /* 24..31, 0xff000000 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMYUVDMA_ROOT_DOMAIN_REGISTER_5;

typedef union {
        struct /* 0x3A81301C */ {
                FIELD CAMYUVDMA_ROOT_LTMSTO_R1_GDOMAIN                            :  8;    /*  0.. 7, 0x000000ff */
                FIELD CAMYUVDMA_ROOT_LTMSTO_R2_GDOMAIN                            :  8;    /*  8..15, 0x0000ff00 */
                FIELD rsv_16                                                      : 16;    /* 16..31, 0xffff0000 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMYUVDMA_ROOT_DOMAIN_REGISTER_6;

typedef union {
        struct /* 0x3A813020 */ {
                FIELD CAMYUVDMA_ROOT_AEO_R1_GDOMAIN                               :  8;    /*  0.. 7, 0x000000ff */
                FIELD CAMYUVDMA_ROOT_AEHO_R1_GDOMAIN                              :  8;    /*  8..15, 0x0000ff00 */
                FIELD CAMYUVDMA_ROOT_AEDO_R1_GDOMAIN                              :  8;    /* 16..23, 0x00ff0000 */
                FIELD rsv_24                                                      :  8;    /* 24..31, 0xff000000 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMYUVDMA_ROOT_DOMAIN_REGISTER_7;

typedef union {
        struct /* 0x3A813024 */ {
                FIELD CAMYUVDMA_ROOT_AFO_R1_GDOMAIN                               :  8;    /*  0.. 7, 0x000000ff */
                FIELD CAMYUVDMA_ROOT_TSFSO_R1_GDOMAIN                             :  8;    /*  8..15, 0x0000ff00 */
                FIELD CAMYUVDMA_ROOT_AWBO_R1_GDOMAIN                              :  8;    /* 16..23, 0x00ff0000 */
                FIELD CAMYUVDMA_ROOT_AWBO_R2_GDOMAIN                              :  8;    /* 24..31, 0xff000000 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMYUVDMA_ROOT_DOMAIN_REGISTER_8;

typedef union {
        struct /* 0x3A813044 */ {
                FIELD CAMYUVDMA_ROOT_YUVO_R1_GSECURE                              :  1;    /*  0.. 0, 0x00000001 */
                FIELD CAMYUVDMA_ROOT_YUVBO_R1_GSECURE                             :  1;    /*  1.. 1, 0x00000002 */
                FIELD CAMYUVDMA_ROOT_YUVCO_R1_GSECURE                             :  1;    /*  2.. 2, 0x00000004 */
                FIELD CAMYUVDMA_ROOT_YUVDO_R1_GSECURE                             :  1;    /*  3.. 3, 0x00000008 */
                FIELD CAMYUVDMA_ROOT_YUVO_R3_GSECURE                              :  1;    /*  4.. 4, 0x00000010 */
                FIELD CAMYUVDMA_ROOT_YUVBO_R3_GSECURE                             :  1;    /*  5.. 5, 0x00000020 */
                FIELD CAMYUVDMA_ROOT_YUVCO_R3_GSECURE                             :  1;    /*  6.. 6, 0x00000040 */
                FIELD CAMYUVDMA_ROOT_YUVDO_R3_GSECURE                             :  1;    /*  7.. 7, 0x00000080 */
                FIELD CAMYUVDMA_ROOT_YUVO_R2_GSECURE                              :  1;    /*  8.. 8, 0x00000100 */
                FIELD CAMYUVDMA_ROOT_YUVBO_R2_GSECURE                             :  1;    /*  9.. 9, 0x00000200 */
                FIELD CAMYUVDMA_ROOT_YUVO_R4_GSECURE                              :  1;    /* 10..10, 0x00000400 */
                FIELD CAMYUVDMA_ROOT_YUVBO_R4_GSECURE                             :  1;    /* 11..11, 0x00000800 */
                FIELD CAMYUVDMA_ROOT_TCYSO_R1_GSECURE                             :  1;    /* 12..12, 0x00001000 */
                FIELD CAMYUVDMA_ROOT_RZH1N2TO_R2_GSECURE                          :  1;    /* 13..13, 0x00002000 */
                FIELD CAMYUVDMA_ROOT_DRZH2NO_R1_GSECURE                           :  1;    /* 14..14, 0x00004000 */
                FIELD CAMYUVDMA_ROOT_DRZH2NO_R8_GSECURE                           :  1;    /* 15..15, 0x00008000 */
                FIELD CAMYUVDMA_ROOT_DRZS4NO_R3_GSECURE                           :  1;    /* 16..16, 0x00010000 */
                FIELD CAMYUVDMA_ROOT_DRZH1NO_R1_GSECURE                           :  1;    /* 17..17, 0x00020000 */
                FIELD CAMYUVDMA_ROOT_DRZH1NBO_R1_GSECURE                          :  1;    /* 18..18, 0x00040000 */
                FIELD CAMYUVDMA_ROOT_DRZH2NO_R13_GSECURE                          :  1;    /* 19..19, 0x00080000 */
                FIELD rsv_20                                                      : 12;    /* 20..31, 0xfff00000 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMYUVDMA_ROOT_SECURE_REGISTER_0;

typedef union {
        struct /* 0x3A813048 */ {
                FIELD CAMYUVDMA_ROOT_GMPO_R1_GSECURE                              :  1;    /*  0.. 0, 0x00000001 */
                FIELD CAMYUVDMA_ROOT_GRMGO_R1_GSECURE                             :  1;    /*  1.. 1, 0x00000002 */
                FIELD CAMYUVDMA_ROOT_LTMSBO_R1_GSECURE                            :  1;    /*  2.. 2, 0x00000004 */
                FIELD CAMYUVDMA_ROOT_LTMSGO_R1_GSECURE                            :  1;    /*  3.. 3, 0x00000008 */
                FIELD CAMYUVDMA_ROOT_LTMSTO_R1_GSECURE                            :  1;    /*  4.. 4, 0x00000010 */
                FIELD CAMYUVDMA_ROOT_LTMSTO_R2_GSECURE                            :  1;    /*  5.. 5, 0x00000020 */
                FIELD CAMYUVDMA_ROOT_AEO_R1_GSECURE                               :  1;    /*  6.. 6, 0x00000040 */
                FIELD CAMYUVDMA_ROOT_AEDO_R1_GSECURE                              :  1;    /*  7.. 7, 0x00000080 */
                FIELD CAMYUVDMA_ROOT_AEHO_R1_GSECURE                              :  1;    /*  8.. 8, 0x00000100 */
                FIELD CAMYUVDMA_ROOT_AWBO_R1_GSECURE                              :  1;    /*  9.. 9, 0x00000200 */
                FIELD CAMYUVDMA_ROOT_AWBO_R2_GSECURE                              :  1;    /* 10..10, 0x00000400 */
                FIELD CAMYUVDMA_ROOT_AFO_R1_GSECURE                               :  1;    /* 11..11, 0x00000800 */
                FIELD CAMYUVDMA_ROOT_TSFSO_R1_GSECURE                             :  1;    /* 12..12, 0x00001000 */
                FIELD rsv_13                                                      : 19;    /* 13..31, 0xffffe000 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMYUVDMA_ROOT_SECURE_REGISTER_1;

typedef union {
        struct /* 0x3A700250 */ {
                FIELD CAMCTL_SEP_I_TIF_DL_EN                                      :  1;    /*  0.. 0, 0x00000001 */
                FIELD CAMCTL_SEP_I2_TIF_DL_EN                                     :  1;    /*  1.. 1, 0x00000002 */
                FIELD rsv_2                                                       :  1;    /*  2.. 2, 0x00000004 */
                FIELD CAMCTL_ADL_A_O_TIF_DL_EN                                    :  1;    /*  3.. 3, 0x00000008 */
                FIELD rsv_4                                                       :  1;    /*  4.. 4, 0x00000010 */
                FIELD CAMCTL_MRG_R6_I_TIF_DL_EN                                   :  1;    /*  5.. 5, 0x00000020 */
                FIELD CAMCTL_PMRG_R6_I_TIF_DL_EN                                  :  1;    /*  6.. 6, 0x00000040 */
                FIELD CAMCTL_PMRG_R7_I_TIF_DL_EN                                  :  1;    /*  7.. 7, 0x00000080 */
                FIELD CAMCTL_DRZB2N_O_TIF_DL_EN                                   :  1;    /*  8.. 8, 0x00000100 */
                FIELD CAMCTL_DRZB2N_BO_TIF_DL_EN                                  :  1;    /*  9.. 9, 0x00000200 */
                FIELD CAMCTL_DRZB2N_CO_TIF_DL_EN                                  :  1;    /* 10..10, 0x00000400 */
                FIELD CAMCTL_DRZB2N_DO_TIF_DL_EN                                  :  1;    /* 11..11, 0x00000800 */
                FIELD CAMCTL_ADL_EXP_SRC_I_TIF_DL_EN                              :  1;    /* 12..12, 0x00001000 */
                FIELD CAMCTL_PMRG_R8_I_TIF_DL_EN                                  :  1;    /* 13..13, 0x00002000 */
                FIELD CAMCTL_PMRG_R10_I_TIF_DL_EN                                 :  1;    /* 14..14, 0x00004000 */
                FIELD rsv_15                                                      : 17;    /* 15..31, 0xffff8000 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMCTL_TIF_DL_EN;

typedef union {
        struct /* 0x3A700254 */ {
                FIELD rsv_0                                                       :  2;    /*  0.. 1, 0x00000003 */
                FIELD CAMCTL_DCIF_DL_EN                                           :  1;    /*  2.. 2, 0x00000004 */
                FIELD CAMCTL_SENINF_DL_EN                                         :  1;    /*  3.. 3, 0x00000008 */
                FIELD CAMCTL_SEP_I_CTL_DL_EN                                      :  1;    /*  4.. 4, 0x00000010 */
                FIELD CAMCTL_SEP_I2_CTL_DL_EN                                     :  1;    /*  5.. 5, 0x00000020 */
                FIELD rsv_6                                                       : 26;    /*  6..31, 0xffffffc0 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMCTL_OTR_DL_EN;

typedef union {
        struct /* 0x3A740250 */ {
                FIELD CAMCTL4_FUS_SRC_I_TIF_DL_EN                                 :  1;    /*  0.. 0, 0x00000001 */
                FIELD CAMCTL4_PMRG_R9_I_TIF_DL_EN                                 :  1;    /*  1.. 1, 0x00000002 */
                FIELD rsv_2                                                       : 30;    /*  2..31, 0xfffffffc */
        } Bits;
        UINT32 Raw;
} REG_R_CAMCTL4_TIF_DL_EN;

typedef union {
        struct /* 0x3A780250 */ {
                FIELD CAMCTL2_PMRG_R1_I_TIF_DL_EN                                 :  1;    /*  0.. 0, 0x00000001 */
                FIELD CAMCTL2_PMRG_R2_I_TIF_DL_EN                                 :  1;    /*  1.. 1, 0x00000002 */
                FIELD CAMCTL2_PMRG_R3_I_TIF_DL_EN                                 :  1;    /*  2.. 2, 0x00000004 */
                FIELD CAMCTL2_PMRG_R4_I_TIF_DL_EN                                 :  1;    /*  3.. 3, 0x00000008 */
                FIELD CAMCTL2_PMRG_R5_I_TIF_DL_EN                                 :  1;    /*  4.. 4, 0x00000010 */
                FIELD rsv_5                                                       : 27;    /*  5..31, 0xffffffe0 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMCTL2_TIF_DL_EN;

typedef union {
        struct /* 0x3A7A0250 */ {
                FIELD CAMCTL5_MRG_R4_I_TIF_DL_EN                                  :  1;    /*  0.. 0, 0x00000001 */
                FIELD CAMCTL5_MRG_R8_I_TIF_DL_EN                                  :  1;    /*  1.. 1, 0x00000002 */
                FIELD rsv_2                                                       : 30;    /*  2..31, 0xfffffffc */
        } Bits;
        UINT32 Raw;
} REG_R_CAMCTL5_TIF_DL_EN;

/* SLC */
typedef union {
        struct /* 0x3A710028 */ {
                FIELD CAMRAWDMATOP_RAWI_R2_SLC_BID                                :  2;    /*  0.. 1, 0x00000003 */
                FIELD CAMRAWDMATOP_RAWI_R2_SLC_GID                                :  7;    /*  2.. 8, 0x000001fc */
                FIELD CAMRAWDMATOP_UFDI_R2_SLC_BID                                :  2;    /*  9..10, 0x00000600 */
                FIELD CAMRAWDMATOP_UFDI_R2_SLC_GID                                :  7;    /* 11..17, 0x0003f800 */
                FIELD CAMRAWDMATOP_RAWI_R3_SLC_BID                                :  2;    /* 18..19, 0x000c0000 */
                FIELD CAMRAWDMATOP_RAWI_R3_SLC_GID                                :  7;    /* 20..26, 0x07f00000 */
                FIELD rsv_27                                                      :  5;    /* 27..31, 0xf8000000 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMRAWDMATOP_ISC_GID9_REGISTER_2;

typedef union {
        struct /* 0x3A71002C */ {
                FIELD CAMRAWDMATOP_UFDI_R3_SLC_BID                                :  2;    /*  0.. 1, 0x00000003 */
                FIELD CAMRAWDMATOP_UFDI_R3_SLC_GID                                :  7;    /*  2.. 8, 0x000001fc */
                FIELD CAMRAWDMATOP_RAWI_R5_SLC_BID                                :  2;    /*  9..10, 0x00000600 */
                FIELD CAMRAWDMATOP_RAWI_R5_SLC_GID                                :  7;    /* 11..17, 0x0003f800 */
                FIELD CAMRAWDMATOP_UFDI_R5_SLC_BID                                :  2;    /* 18..19, 0x000c0000 */
                FIELD CAMRAWDMATOP_UFDI_R5_SLC_GID                                :  7;    /* 20..26, 0x07f00000 */
                FIELD rsv_27                                                      :  5;    /* 27..31, 0xf8000000 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMRAWDMATOP_ISC_GID9_REGISTER_3;

typedef union {
        struct /* 0x3A7100F8 */ {
                FIELD CAMRAWDMATOP_RAWI_R2_AXSLC                                  :  5;    /*  0.. 4, 0x0000001f */
                FIELD rsv_5                                                       :  3;    /*  5.. 7, 0x000000e0 */
                FIELD CAMRAWDMATOP_UFDI_R2_AXSLC                                  :  5;    /*  8..12, 0x00001f00 */
                FIELD rsv_13                                                      :  3;    /* 13..15, 0x0000e000 */
                FIELD CAMRAWDMATOP_RAWI_R3_AXSLC                                  :  5;    /* 16..20, 0x001f0000 */
                FIELD rsv_21                                                      :  3;    /* 21..23, 0x00e00000 */
                FIELD CAMRAWDMATOP_UFDI_R3_AXSLC                                  :  5;    /* 24..28, 0x1f000000 */
                FIELD rsv_29                                                      :  3;    /* 29..31, 0xe0000000 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMRAWDMATOP_AXSLC_REGISTER_1;

typedef union {
        struct /* 0x3A7100FC */ {
                FIELD CAMRAWDMATOP_RAWI_R5_AXSLC                                  :  5;    /*  0.. 4, 0x0000001f */
                FIELD rsv_5                                                       :  3;    /*  5.. 7, 0x000000e0 */
                FIELD CAMRAWDMATOP_UFDI_R5_AXSLC                                  :  5;    /*  8..12, 0x00001f00 */
                FIELD rsv_13                                                      : 19;    /* 13..31, 0xffffe000 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMRAWDMATOP_AXSLC_REGISTER_2;

typedef union {
        struct /* 0x3A790024 */ {
                FIELD CAMYUVDMATOP_YUVDO_R1_SLC_BID                               :  2;    /*  0.. 1, 0x00000003 */
                FIELD CAMYUVDMATOP_YUVDO_R1_SLC_GID                               :  7;    /*  2.. 8, 0x000001fc */
                FIELD CAMYUVDMATOP_YUVO_R3_SLC_BID                                :  2;    /*  9..10, 0x00000600 */
                FIELD CAMYUVDMATOP_YUVO_R3_SLC_GID                                :  7;    /* 11..17, 0x0003f800 */
                FIELD CAMYUVDMATOP_YUVBO_R3_SLC_BID                               :  2;    /* 18..19, 0x000c0000 */
                FIELD CAMYUVDMATOP_YUVBO_R3_SLC_GID                               :  7;    /* 20..26, 0x07f00000 */
                FIELD rsv_27                                                      :  5;    /* 27..31, 0xf8000000 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMYUVDMATOP_ISC_GID9_REGISTER_1;

typedef union {
        struct /* 0x3A790028 */ {
                FIELD CAMYUVDMATOP_YUVCO_R3_SLC_BID                               :  2;    /*  0.. 1, 0x00000003 */
                FIELD CAMYUVDMATOP_YUVCO_R3_SLC_GID                               :  7;    /*  2.. 8, 0x000001fc */
                FIELD CAMYUVDMATOP_YUVDO_R3_SLC_BID                               :  2;    /*  9..10, 0x00000600 */
                FIELD CAMYUVDMATOP_YUVDO_R3_SLC_GID                               :  7;    /* 11..17, 0x0003f800 */
                FIELD CAMYUVDMATOP_YUVO_R2_SLC_BID                                :  2;    /* 18..19, 0x000c0000 */
                FIELD CAMYUVDMATOP_YUVO_R2_SLC_GID                                :  7;    /* 20..26, 0x07f00000 */
                FIELD rsv_27                                                      :  5;    /* 27..31, 0xf8000000 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMYUVDMATOP_ISC_GID9_REGISTER_2;

typedef union {
        struct /* 0x3A79002C */ {
                FIELD CAMYUVDMATOP_YUVBO_R2_SLC_BID                               :  2;    /*  0.. 1, 0x00000003 */
                FIELD CAMYUVDMATOP_YUVBO_R2_SLC_GID                               :  7;    /*  2.. 8, 0x000001fc */
                FIELD CAMYUVDMATOP_YUVO_R4_SLC_BID                                :  2;    /*  9..10, 0x00000600 */
                FIELD CAMYUVDMATOP_YUVO_R4_SLC_GID                                :  7;    /* 11..17, 0x0003f800 */
                FIELD CAMYUVDMATOP_YUVBO_R4_SLC_BID                               :  2;    /* 18..19, 0x000c0000 */
                FIELD CAMYUVDMATOP_YUVBO_R4_SLC_GID                               :  7;    /* 20..26, 0x07f00000 */
                FIELD rsv_27                                                      :  5;    /* 27..31, 0xf8000000 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMYUVDMATOP_ISC_GID9_REGISTER_3;

typedef union {
        struct /* 0x3A790034 */ {
                FIELD CAMYUVDMATOP_DRZH2NO_R1_SLC_BID                             :  2;    /*  0.. 1, 0x00000003 */
                FIELD CAMYUVDMATOP_DRZH2NO_R1_SLC_GID                             :  7;    /*  2.. 8, 0x000001fc */
                FIELD CAMYUVDMATOP_DRZH2NO_R8_SLC_BID                             :  2;    /*  9..10, 0x00000600 */
                FIELD CAMYUVDMATOP_DRZH2NO_R8_SLC_GID                             :  7;    /* 11..17, 0x0003f800 */
                FIELD CAMYUVDMATOP_DRZS4NO_R3_SLC_BID                             :  2;    /* 18..19, 0x000c0000 */
                FIELD CAMYUVDMATOP_DRZS4NO_R3_SLC_GID                             :  7;    /* 20..26, 0x07f00000 */
                FIELD rsv_27                                                      :  5;    /* 27..31, 0xf8000000 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMYUVDMATOP_ISC_GID9_REGISTER_5;

typedef union {
        struct /* 0x3A7900B4 */ {
                FIELD CAMYUVDMATOP_YUVO_R3_AXSLC                                  :  5;    /*  0.. 4, 0x0000001f */
                FIELD rsv_5                                                       :  3;    /*  5.. 7, 0x000000e0 */
                FIELD CAMYUVDMATOP_YUVBO_R3_AXSLC                                 :  5;    /*  8..12, 0x00001f00 */
                FIELD rsv_13                                                      :  3;    /* 13..15, 0x0000e000 */
                FIELD CAMYUVDMATOP_YUVCO_R3_AXSLC                                 :  5;    /* 16..20, 0x001f0000 */
                FIELD rsv_21                                                      :  3;    /* 21..23, 0x00e00000 */
                FIELD CAMYUVDMATOP_YUVDO_R3_AXSLC                                 :  5;    /* 24..28, 0x1f000000 */
                FIELD rsv_29                                                      :  3;    /* 29..31, 0xe0000000 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMYUVDMATOP_AXSLC_REGISTER_1;

typedef union {
        struct /* 0x3A7900B8 */ {
                FIELD CAMYUVDMATOP_YUVO_R2_AXSLC                                  :  5;    /*  0.. 4, 0x0000001f */
                FIELD rsv_5                                                       :  3;    /*  5.. 7, 0x000000e0 */
                FIELD CAMYUVDMATOP_YUVBO_R2_AXSLC                                 :  5;    /*  8..12, 0x00001f00 */
                FIELD rsv_13                                                      :  3;    /* 13..15, 0x0000e000 */
                FIELD CAMYUVDMATOP_YUVO_R4_AXSLC                                  :  5;    /* 16..20, 0x001f0000 */
                FIELD rsv_21                                                      :  3;    /* 21..23, 0x00e00000 */
                FIELD CAMYUVDMATOP_YUVBO_R4_AXSLC                                 :  5;    /* 24..28, 0x1f000000 */
                FIELD rsv_29                                                      :  3;    /* 29..31, 0xe0000000 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMYUVDMATOP_AXSLC_REGISTER_2;

typedef union {
		struct /* 0x3A7900C0 */ {
        		FIELD CAMYUVDMATOP_DRZS4NO_R3_AXSLC                               :  5;    /*  0.. 4, 0x0000001f */
                FIELD rsv_5                                                       :  3;    /*  5.. 7, 0x000000e0 */
                FIELD CAMYUVDMATOP_DRZH1NO_R1_AXSLC                               :  5;    /*  8..12, 0x00001f00 */
                FIELD rsv_13                                                      :  3;    /* 13..15, 0x0000e000 */
                FIELD CAMYUVDMATOP_DRZH1NBO_R1_AXSLC                              :  5;    /* 16..20, 0x001f0000 */
                FIELD rsv_21                                                      :  3;    /* 21..23, 0x00e00000 */
                FIELD CAMYUVDMATOP_DRZH2NO_R13_AXSLC                              :  5;    /* 24..28, 0x1f000000 */
                FIELD rsv_29                                                      :  3;    /* 29..31, 0xe0000000 */
        } Bits;
        UINT32 Raw;
} REG_R_CAMYUVDMATOP_AXSLC_REGISTER_4;

int isp_sec_configCam_platform(uint64_t bSecure, uint64_t cam_id);
int isp_sec_configCamsv_platform(uint64_t bSecure, uint64_t cam_id);
int isp_sec_streamOn_platform(uint64_t without_tg, uint64_t CamModule);
int isp_sec_slc_config_platform(uint64_t CamModule, uint64_t portID, uint64_t with_discard, uint64_t En);

#endif
