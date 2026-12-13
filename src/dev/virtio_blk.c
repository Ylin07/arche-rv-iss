#include "rv/bus.h"
#include "rv/dev.h"
#include "rv/mem.h"

#include <stdio.h>
#include <stdlib.h>

#define VIRTIO_MAGIC      0x74726976u
#define VIRTIO_VENDOR     0x554d4551u
#define VIRTIO_QUEUE_MAX  8u
#define VIRTIO_BLK_SECTOR 512ULL
#define VIRTIO_DEF_SIZE   (64ULL * 1024)

enum {
    VIRTIO_REG_MAGIC       = 0x000,
    VIRTIO_REG_VERSION     = 0x004,
    VIRTIO_REG_DEVICE_ID   = 0x008,
    VIRTIO_REG_VENDOR_ID   = 0x00c,
    VIRTIO_REG_QUEUE_MAX   = 0x034,
    VIRTIO_REG_QUEUE_NUM   = 0x038,
    VIRTIO_REG_QUEUE_READY = 0x044,
    VIRTIO_REG_NOTIFY      = 0x050,
    VIRTIO_REG_IRQ_STATUS  = 0x060,
    VIRTIO_REG_IRQ_ACK     = 0x064,
    VIRTIO_REG_STATUS      = 0x070,
    VIRTIO_REG_DESC_LO     = 0x080,
    VIRTIO_REG_DESC_HI     = 0x084,
    VIRTIO_REG_AVAIL_LO    = 0x090,
    VIRTIO_REG_AVAIL_HI    = 0x094,
    VIRTIO_REG_USED_LO     = 0x0a0,
    VIRTIO_REG_USED_HI     = 0x0a4,
    VIRTIO_REG_CAPACITY_LO = 0x100,
    VIRTIO_REG_CAPACITY_HI = 0x104,
};

static u8 *disk;
static u64 disk_size;
static u32 status, irq_status, queue_num, queue_ready;
static u64 desc_addr, avail_addr, used_addr;
static u16 last_avail;

static void set_lo(u64 *reg, u32 val)
{
    *reg = (*reg & 0xffffffff00000000ULL) | val;
}

static void set_hi(u64 *reg, u32 val)
{
    *reg = (*reg & 0x00000000ffffffffULL) | ((u64)val << 32);
}

static void virtio_process_req(u16 head)
{
    u64 d0 = desc_addr + (u64)head * 16;
    u64 h  = mem_read(d0, 8);
    u16 i1 = (u16)mem_read(d0 + 14, 2);

    u64 d1   = desc_addr + (u64)i1 * 16;
    u64 buf  = mem_read(d1, 8);
    u32 len  = (u32)mem_read(d1 + 8, 4);
    u16 i2   = (u16)mem_read(d1 + 14, 2);
    u64 d2   = desc_addr + (u64)i2 * 16;
    u64 stat = mem_read(d2, 8);

    u32 type   = (u32)mem_read(h, 4);
    u64 sector = mem_read(h + 8, 8);
    u64 off    = sector * VIRTIO_BLK_SECTOR;
    u8  res    = 1; // IOERR

    if (off <= disk_size && len <= disk_size - off) {
        if (type == 0) {
            mem_load(buf, disk + off, len);
            res = 0;
        } else if (type == 1) {
            for (u32 i = 0; i < len; i++)
                disk[off + i] = (u8)mem_read(buf + i, 1);
            res = 0;
        }
    }

    mem_write(stat, 1, res);

    u16 used_idx = (u16)mem_read(used_addr + 2, 2);
    u64 elem     = used_addr + 4 + (u64)(used_idx % queue_num) * 8;
    mem_write(elem, 4, head);
    mem_write(elem + 4, 4, (type == 0 ? len : 0) + 1);
    mem_write(used_addr + 2, 2, used_idx + 1);
}

static void virtio_notify(void)
{
    if (!queue_ready || queue_num == 0 || !disk) return;

    u16 avail_idx = (u16)mem_read(avail_addr + 2, 2);
    while (last_avail != avail_idx) {
        u16 head = (u16)mem_read(avail_addr + 4 + (u64)(last_avail % queue_num) * 2, 2);
        virtio_process_req(head);
        last_avail++;
    }

    irq_status |= 1;
    plic_set_irq(VIRTIO_IRQ, true);
}

static u64 virtio_read(u64 offset, u8 len)
{
    (void)len;
    u64 sectors = disk_size / VIRTIO_BLK_SECTOR;

    switch (offset) {
    case VIRTIO_REG_MAGIC:       return VIRTIO_MAGIC;
    case VIRTIO_REG_VERSION:     return 2;
    case VIRTIO_REG_DEVICE_ID:   return 2;
    case VIRTIO_REG_VENDOR_ID:   return VIRTIO_VENDOR;
    case VIRTIO_REG_QUEUE_MAX:   return VIRTIO_QUEUE_MAX;
    case VIRTIO_REG_QUEUE_READY: return queue_ready;
    case VIRTIO_REG_IRQ_STATUS:  return irq_status;
    case VIRTIO_REG_STATUS:      return status;
    case VIRTIO_REG_CAPACITY_LO: return (u32)sectors;
    case VIRTIO_REG_CAPACITY_HI: return (u32)(sectors >> 32);
    default:                     return 0;
    }
}

static void virtio_write(u64 offset, u8 len, u64 val)
{
    (void)len;
    u32 v = (u32)val;

    switch (offset) {
    case VIRTIO_REG_QUEUE_NUM:   queue_num = v; break;
    case VIRTIO_REG_QUEUE_READY: queue_ready = v; break;
    case VIRTIO_REG_NOTIFY:      virtio_notify(); break;
    case VIRTIO_REG_IRQ_ACK:
        irq_status &= ~v;
        plic_set_irq(VIRTIO_IRQ, irq_status != 0);
        break;
    case VIRTIO_REG_STATUS:
        status = v;
        if (v == 0) {
            queue_ready = irq_status = last_avail = 0;
            plic_set_irq(VIRTIO_IRQ, false);
        }
        break;
    case VIRTIO_REG_DESC_LO:  set_lo(&desc_addr, v); break;
    case VIRTIO_REG_DESC_HI:  set_hi(&desc_addr, v); break;
    case VIRTIO_REG_AVAIL_LO: set_lo(&avail_addr, v); break;
    case VIRTIO_REG_AVAIL_HI: set_hi(&avail_addr, v); break;
    case VIRTIO_REG_USED_LO:  set_lo(&used_addr, v); break;
    case VIRTIO_REG_USED_HI:  set_hi(&used_addr, v); break;
    default:                  break;
    }
}

void virtio_blk_init(const char *path)
{
    free(disk);
    disk = NULL;

    if (path) {
        FILE *f = fopen(path, "rb");
        if (f && fseek(f, 0, SEEK_END) == 0) {
            long n = ftell(f);
            if (n > 0 && fseek(f, 0, SEEK_SET) == 0) {
                disk = (u8 *)calloc(1, (size_t)n);
                if (disk && fread(disk, 1, (size_t)n, f) == (size_t)n)
                    disk_size = (u64)n;
                else {
                    free(disk);
                    disk = NULL;
                }
            }
        }
        if (f) fclose(f);
    }

    if (!disk) {
        disk_size = VIRTIO_DEF_SIZE;
        disk      = (u8 *)calloc(1, disk_size);
    }

    status = irq_status = queue_num = queue_ready = 0;
    desc_addr = avail_addr = used_addr = 0;
    last_avail                         = 0;

    bus_register((bus_dev_t){
        .base  = VIRTIO_BASE,
        .size  = VIRTIO_SIZE,
        .read  = virtio_read,
        .write = virtio_write,
    });
}
