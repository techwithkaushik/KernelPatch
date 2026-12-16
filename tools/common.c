/* SPDX-License-Identifier: GPL-2.0-or-later */
/* 
 * Copyright (C) 2024 bmax121. All Rights Reserved.
 */

#include "common.h"
#include "order.h"

bool log_enable = false;

int can_b_imm(uint64_t from, uint64_t to)
{
    // B: 128M
    uint32_t imm26 = 1 << 25 << 2;
    return (to >= from && to - from <= imm26) || (from >= to && from - to <= imm26);
}

int b(uint32_t *buf, uint64_t from, uint64_t to)
{
    if (can_b_imm(from, to)) {
        buf[0] = 0x14000000u | (((to - from) & 0x0FFFFFFFu) >> 2u);
        return 4;
    }
    return 0;
}

int32_t relo_branch_func(const char *img, int32_t func_offset)
{
    uint32_t inst;
    memcpy(&inst, img + func_offset, sizeof(inst));
    int32_t relo_offset = func_offset;
    if (INSN_IS_B(inst)) {
        uint64_t imm26 = bits32(inst, 25, 0);
        uint64_t imm64 = sign64_extend(imm26 << 2u, 28u);
        relo_offset = func_offset + (int32_t)imm64;
        tools_logi("relocate branch function 0x%x to 0x%x\n", func_offset, relo_offset);
    }
    return relo_offset;
}

void read_file_align(const char *path, char **con, int *out_len, int align)
{
    if (!path || !con || !out_len || align <= 0) {
        tools_loge_exit("invalid read_file_align arguments\n");
    }

    FILE *fp = fopen(path, "rb");
    if (!fp) tools_log_errno_exit("open file %s\n", path);

    if (fseek(fp, 0, SEEK_END) != 0) {
        int saved_errno = errno ? errno : EIO;
        fclose(fp);
        errno = saved_errno;
        tools_log_errno_exit("seek file %s\n", path);
    }

    long file_len = ftell(fp);
    if (file_len < 0 || (uint64_t)file_len > (uint64_t)INT32_MAX) {
        fclose(fp);
        tools_loge_exit("file %s is too large or its size cannot be determined\n", path);
    }

    if (fseek(fp, 0, SEEK_SET) != 0) {
        int saved_errno = errno ? errno : EIO;
        fclose(fp);
        errno = saved_errno;
        tools_log_errno_exit("rewind file %s\n", path);
    }

    int len = (int)file_len;
    uint64_t aligned_len = align_ceil((uint64_t)len, (uint64_t)align);
    if (aligned_len > (uint64_t)INT32_MAX || aligned_len > (uint64_t)SIZE_MAX) {
        fclose(fp);
        tools_loge_exit("aligned file %s exceeds the supported buffer size\n", path);
    }

    size_t alloc_len = aligned_len ? (size_t)aligned_len : 1;
    char *buf = (char *)malloc(alloc_len);
    if (!buf) {
        int saved_errno = errno ? errno : ENOMEM;
        fclose(fp);
        errno = saved_errno;
        tools_log_errno_exit("allocate buffer for %s\n", path);
    }

    size_t readlen = fread(buf, 1, (size_t)len, fp);
    if (readlen != (size_t)len || ferror(fp)) {
        free(buf);
        fclose(fp);
        tools_loge_exit("short or failed read from file %s\n", path);
    }
    if (fclose(fp) != 0) {
        int saved_errno = errno ? errno : EIO;
        free(buf);
        errno = saved_errno;
        tools_log_errno_exit("close file %s after reading\n", path);
    }

    memset(buf + len, 0, (size_t)aligned_len - (size_t)len);
    *con = buf;
    *out_len = (int)aligned_len;
}

void write_file(const char *path, const char *con, int len, bool append)
{
    if (!path || (!con && len != 0) || len < 0) {
        errno = EINVAL;
        tools_log_errno_exit("invalid write_file arguments for %s\n", path ? path : "(null)");
    }

    FILE *fout = fopen(path, append ? "ab" : "wb");
    if (!fout) tools_log_errno_exit("open file %s\n", path);

    if (len != 0 && fwrite(con, 1, (size_t)len, fout) != (size_t)len) {
        int saved_errno = errno ? errno : EIO;
        fclose(fout);
        errno = saved_errno;
        tools_log_errno_exit("write file %s\n", path);
    }
    if (fclose(fout) != 0) {
        if (!errno) errno = EIO;
        tools_log_errno_exit("close file %s\n", path);
    }
}

int64_t int_unpack(void *ptr, int32_t size, bool is_be)
{
    bool swp = is_be ^ is_be();
    int64_t res64;
    int32_t res32;
    int16_t res16;
    switch (size) {
    case 8:
        memcpy(&res64, ptr, sizeof(res64));
        return swp ? i64swp(res64) : res64;
    case 4:
        memcpy(&res32, ptr, sizeof(res32));
        return swp ? i32swp(res32) : res32;
    case 2:
        memcpy(&res16, ptr, sizeof(res16));
        return swp ? i16swp(res16) : res16;
    default: {
        int8_t value;
        memcpy(&value, ptr, sizeof(value));
        return value;
    }
    }
}

uint64_t uint_unpack(void *ptr, int32_t size, bool is_be)
{
    bool swp = is_be ^ is_be();
    uint64_t res64;
    uint32_t res32;
    uint16_t res16;
    switch (size) {
    case 8:
        memcpy(&res64, ptr, sizeof(res64));
        return swp ? u64swp(res64) : res64;
    case 4:
        memcpy(&res32, ptr, sizeof(res32));
        return swp ? u32swp(res32) : res32;
    case 2:
        memcpy(&res16, ptr, sizeof(res16));
        return swp ? u16swp(res16) : res16;
    default: {
        uint8_t value;
        memcpy(&value, ptr, sizeof(value));
        return value;
    }
    }
}
