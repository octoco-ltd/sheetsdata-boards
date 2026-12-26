#pragma once
extern int loader_flag;
#define LP_AON_SYS_CFG_REG 0
#define LP_AON_FORCE_DOWNLOAD_BOOT 1
#define REG_SET_BIT(r, b) (loader_flag |= (b))
