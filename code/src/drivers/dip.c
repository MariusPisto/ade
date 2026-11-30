#include "dip.h"

#include "drivers/soft_i2c.h"

/* Protocol of Seeed's Grove_Multi_Switch library: write a command byte, STOP,
 * then read the answer in a new transaction. */
#define DIP_ADDR           0x03
#define CMD_GET_DEV_ID     0x00  /* 4 bytes, little endian: PID, VID */
#define CMD_GET_DEV_EVENT  0x01  /* 4-byte event word, then 1 byte per switch */
#define CMD_EVENT_DET_MODE 0x02

#define DEV_ID_6_POS_DIP   0x28860003UL  /* VID 0x2886 (Seeed), PID 0x0003 */
#define ID_TRIES           4
#define EVENT_HEADER_LEN   4
#define RAW_STATUS_OFF     0x01  /* bit 0 of a switch byte: 1 = OFF, 0 = ON */

static bool command(uint8_t cmd)
{
    bool ok = si2c_start(DIP_ADDR, false) && si2c_write(cmd);
    si2c_stop();
    return ok;
}

static bool read_reg(uint8_t cmd, uint8_t *buf, uint8_t len)
{
    if (!command(cmd))
        return false;
    bool ok = si2c_start(DIP_ADDR, true);
    if (ok)
        for (uint8_t i = 0; i < len; i++)
            buf[i] = si2c_read(i + 1 < len);  /* NACK the last byte */
    si2c_stop();
    return ok;
}

bool dip_init(void)
{
    uint8_t id[4];

    for (uint8_t try = 0; try < ID_TRIES; try++) {
        if (!read_reg(CMD_GET_DEV_ID, id, sizeof(id)))
            continue;
        uint32_t dev_id = id[0] | (uint16_t)id[1] << 8 |
                          (uint32_t)id[2] << 16 | (uint32_t)id[3] << 24;
        if (dev_id == DEV_ID_6_POS_DIP)
            return command(CMD_EVENT_DET_MODE);  /* as Seeed's example does */
    }
    return false;
}

bool dip_read(uint8_t *bits)
{
    uint8_t buf[EVENT_HEADER_LEN + DIP_COUNT];

    if (!read_reg(CMD_GET_DEV_EVENT, buf, sizeof(buf)))
        return false;

    uint8_t v = 0;
    for (uint8_t i = 0; i < DIP_COUNT; i++) {
        v <<= 1;  /* switch 1 ends up in bit 5 */
        if (!(buf[EVENT_HEADER_LEN + i] & RAW_STATUS_OFF))
            v |= 1;
    }
    *bits = v;
    return true;
}
