#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "gb2312_converter.h"
#include "gb2312_table.h"  // 新的超大表

// GBK 映射参数
#define GBK_HIGH_MIN    0x81
#define GBK_HIGH_MAX    0xFE
#define GBK_LOW_MIN     0x40
#define GBK_LOW_MAX     0xFE
#define GBK_LOW_GAP     0x7F    // 0x7F 是 DEL，不是 GBK 双字节的一部分

// 计算 GBK 在表中的索引
// 高字节 0x81-0xFE，低字节 0x40-0x7E 和 0x80-0xFE
// 每个高字节对应 190 个低字节 (0x7E-0x40+1 + 0xFE-0x80+1 = 63 + 127 = 190)
#define GBK_COLS        190

static inline int gbk_to_index(uint8_t high, uint8_t low)
{
    // 低字节 0x40-0x7E -> 0-62
    // 低字节 0x80-0xFE -> 63-189
    if (low < 0x80) {
        return (high - GBK_HIGH_MIN) * GBK_COLS + (low - GBK_LOW_MIN);
    } else {
        return (high - GBK_HIGH_MIN) * GBK_COLS + (0x7E - 0x40 + 1) + (low - 0x80);
    }
}

char *gb2312_to_utf8(const char *input)
{
    int len = strlen(input);
    // GBK 双字节最多转 4 字节 UTF-8 (Unicode > U+FFFF 的情况，GB18030 有)
    char *output = (char *)malloc(4 * len + 1);
    if (!output) return NULL;
    
    int inIdx = 0, outIdx = 0;

    while (inIdx < len)
    {
        uint8_t c = (uint8_t)input[inIdx];
        
        // ASCII: 直接复制 (0x00-0x7F)
        if (c < 0x80)
        {
            output[outIdx++] = (char)c;
            inIdx++;
            continue;
        }
        
        // GBK/GB18030 双字节: 高字节 0x81-0xFE
        if (c >= GBK_HIGH_MIN && c <= GBK_HIGH_MAX && (inIdx + 1) < len)
        {
            uint8_t c2 = (uint8_t)input[inIdx + 1];
            
            // 低字节有效范围: 0x40-0x7E, 0x80-0xFE
            if ((c2 >= 0x40 && c2 <= 0x7E) || (c2 >= 0x80 && c2 <= 0xFE))
            {
                int idx = gbk_to_index(c, c2);
                uint32_t unicode = gb2312_to_unicode[idx];  // 表要改成 uint32_t，因为 GB18030 有 U+FFFF 以上的
                
                // Unicode -> UTF-8
                if (unicode < 0x80)
                {
                    output[outIdx++] = (char)unicode;
                }
                else if (unicode < 0x800)
                {
                    output[outIdx++] = (char)(0xC0 | (unicode >> 6));
                    output[outIdx++] = (char)(0x80 | (unicode & 0x3F));
                }
                else if (unicode < 0x10000)
                {
                    output[outIdx++] = (char)(0xE0 | (unicode >> 12));
                    output[outIdx++] = (char)(0x80 | ((unicode >> 6) & 0x3F));
                    output[outIdx++] = (char)(0x80 | (unicode & 0x3F));
                }
                else
                {
                    // U+10000 以上，4字节 UTF-8 (GB18030 的 CJK Ext B 等)
                    output[outIdx++] = (char)(0xF0 | (unicode >> 18));
                    output[outIdx++] = (char)(0x80 | ((unicode >> 12) & 0x3F));
                    output[outIdx++] = (char)(0x80 | ((unicode >> 6) & 0x3F));
                    output[outIdx++] = (char)(0x80 | (unicode & 0x3F));
                }
                
                inIdx += 2;
                continue;
            }
        }
        
        // 非法序列：跳过或替换
        output[outIdx++] = '?';
        inIdx++;
    }

    output[outIdx] = '\0';
    return output;
}