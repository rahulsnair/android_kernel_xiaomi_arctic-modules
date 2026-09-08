/*
* Copyright (C) 2015 Spreadtrum Communications Inc .
* This software is licensed under the terms of the GNU General Public
* License version 2, as published by the Free Software Foundation, and
* may be copied,distributed, and modified under those terms.
*
* This program is distributed in the hope that it will be useful,
* but WITHOUT ANY WARRANTY；without even the implied warranty of
* MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE。 See the
* GNU General Public License for more details.
*/

#ifndef _KBASE_DUMP_MEM_INFO_H
#define _KBASE_DUMP_MEM_INFO_H

#include <mali_kbase.h>

/**
 * kbase_mmu_fault_addr_info_show() - show mem info when gpu happend mmu fault.
 *
 * @kctx: The kbase context structure of the target process
 *
 * @fault_addr: the mmu fault address 
 */
void kbase_mmu_fault_addr_info_show(struct kbase_context *kctx, u64 fault_addr);

#endif /* _KBASE_DUMP_KATOM_H */
