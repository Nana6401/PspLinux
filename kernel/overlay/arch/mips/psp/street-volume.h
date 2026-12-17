/* SPDX-License-Identifier: GPL-2.0 */
/* Shared by the kernel and disk-image tests. All addresses in 512-byte sectors. */
#define SAVE_SECTORS 16384U
#define FILE_SECTORS (SAVE_SECTORS + 2U)
#define FIRST_TAG "NUGGET-STREET-SAVE-01-BEGIN"
#define LAST_TAG "NUGGET-STREET-SAVE-01-END"
struct volume {
	u32 start, size, fat, fatsz, root, root_len, data, clusters;
	u32 root_cluster, save;
	u8 spc, width, copies;
};
static u16 le16at(const u8 *p)
{
	return p[0] | p[1] << 8;
}
static u32 le32at(const u8 *p)
{
	return le16at(p) | (u32)le16at(p + 2) << 16;
}
static bool boot_sig(const u8 *b)
{
	return b[510] == 0x55 && b[511] == 0xaa;
}
static bool fat_bpb(const u8 *b)
{
	return boot_sig(b) && (b[0] == 0xeb || b[0] == 0xe9) &&
		le16at(b + 11) == 512 && b[13] && b[13] <= 128 &&
		!(b[13] & (b[13] - 1)) && le16at(b + 14) &&
		(b[16] == 1 || b[16] == 2);
}
static int find_fat(struct volume *v)
{
	u8 b[512];
	u32 limit = 0xffffffffU, base = 0, reserved, fatlen, entries, before;

	memset(v, 0, sizeof(*v));
	if (raw_read(0, b) || !boot_sig(b))
		return -EIO;
	if (!fat_bpb(b)) {
		switch (b[450]) {
		case 4: case 6: case 11: case 12: case 14: break;
		default: return -EINVAL;
		}
		base = le32at(b + 454);
		limit = le32at(b + 458);
		if (!base || !limit || base > 0xffffffffU - limit ||
		    raw_read(base, b) || !fat_bpb(b))
			return -EINVAL;
	}
	v->start = base;
	v->size = le16at(b + 19) ?: le32at(b + 32);
	v->spc = b[13];
	v->copies = b[16];
	reserved = le16at(b + 14);
	entries = le16at(b + 17);
	fatlen = le16at(b + 22) ?: le32at(b + 36);
	if (!v->size || v->size > limit || !fatlen || fatlen > 0x200000U)
		return -EINVAL;
	v->fat = base + reserved;
	v->fatsz = fatlen;
	v->root_len = (entries + 15) / 16;
	before = reserved + fatlen * v->copies + v->root_len;
	if (before >= v->size)
		return -EINVAL;
	v->root = base + before - v->root_len;
	v->data = base + before;
	v->clusters = (v->size - before) / v->spc;
	if (v->clusters < 4085 || v->clusters >= 0x0ffffff0U)
		return -EINVAL;
	v->width = v->clusters >= 65525 ? 4 : 2;
	if (v->clusters + 2 > fatlen * (512 / v->width))
		return -EINVAL;
	if (v->width == 4) {
		v->root_cluster = le32at(b + 44);
		if (entries || le16at(b + 22) || (le16at(b + 40) & 0x80))
			return -EINVAL;
	} else if (!entries || !le16at(b + 22)) {
		return -EINVAL;
	}
	return 0;
}
static bool valid_cluster(const struct volume *v, u32 c)
{
	return c >= 2 && c - 2 < v->clusters &&
	       c < (v->width == 4 ? 0x0ffffff0U : 0xfff0U);
}
static u32 cluster_lba(const struct volume *v, u32 c)
{
	return v->data + (c - 2) * v->spc;
}
struct fat_cache {
	u8 bytes[512];
	u32 tag;
};
static int next_cluster(const struct volume *v, u32 c, struct fat_cache *cache, u32 *next)
{
	u32 idx = c * v->width, lba = v->fat + idx / 512;
	u8 other[512], *p;

	if (!valid_cluster(v, c))
		return -EINVAL;
	if (cache->tag != lba) {
		if (raw_read(lba, cache->bytes) || raw_read(lba + v->fatsz, other) ||
		    memcmp(other, cache->bytes, 512))
			return -EIO;
		cache->tag = lba;
	}
	p = cache->bytes + idx % 512;
	*next = v->width == 4 ? le32at(p) & 0x0fffffff : le16at(p);
	return 0;
}
static int find_save(struct volume *v)
{
	struct fat_cache cache = {0};
	u32 c = v->root_cluster, first = 0, i, j, lba, count, needed;
	u8 b[512];

	v->save = 0;
	if (v->copies != 2)
		return -EINVAL;
	/* Search only root 8.3 entries. Bound traversal even on a cyclic FAT. */
	for (i = 0; i < 128; i++) {
		if (v->width == 4) {
			if (!valid_cluster(v, c))
				return -EINVAL;
			lba = cluster_lba(v, c);
			count = v->spc;
		} else {
			lba = v->root;
			count = v->root_len;
		}
		while (count--) {
			if (raw_read(lba++, b))
				return -EIO;
			for (j = 0; j < 512; j += 32) {
				const u8 *p = b + j;

				if (!p[0])
					return -ENOENT;
				if (memcmp(p, "STREET  SAV", 11))
					continue;
				if ((p[11] & 0x1f) || le32at(p + 28) != FILE_SECTORS * 512)
					return -EINVAL;
				first = le16at(p + 26);
				if (v->width == 4)
					first |= (u32)le16at(p + 20) << 16;
				goto found;
			}
		}
		if (v->width == 2 || next_cluster(v, c, &cache, &c))
			return -ENOENT;
	}
	return -EINVAL;
found:
	needed = (FILE_SECTORS + v->spc - 1) / v->spc;
	if (!valid_cluster(v, first) || needed > v->clusters - (first - 2))
		return -EINVAL;
	for (i = 0; i < needed; i++) {
		u32 next;

		if (next_cluster(v, first + i, &cache, &next))
			return -EIO;
		if (i + 1 == needed) {
			if (next < (v->width == 4 ? 0x0ffffff8U : 0xfff8U))
				return -EINVAL;
		} else if (next != first + i + 1) {
			return -EINVAL;
		}
	}
	lba = cluster_lba(v, first);
	if (raw_read(lba, b) || memcmp(b, FIRST_TAG, sizeof(FIRST_TAG)) ||
	    raw_read(lba + FILE_SECTORS - 1, b) || memcmp(b, LAST_TAG, sizeof(LAST_TAG)) ||
	    raw_read(lba + 1, b) || !fat_bpb(b) || le16at(b + 19) != SAVE_SECTORS ||
	    memcmp(b + 43, "STREETSAVE ", 11))
		return -EINVAL;
	v->save = lba + 1;
	return 0;
}
static int save_transfer(const struct volume *v, u32 offset, u8 *buf, bool write)
{
	u8 check[512];
	u32 lba;

	if (!v->save || offset >= SAVE_SECTORS)
		return -EINVAL;
	lba = v->save + offset;
	if (!write)
		return raw_read(lba, buf);
	if (raw_read(v->save - 1, check) || memcmp(check, FIRST_TAG, sizeof(FIRST_TAG)) ||
	    raw_read(v->save + SAVE_SECTORS, check) || memcmp(check, LAST_TAG, sizeof(LAST_TAG)))
		return -EIO;
	if (raw_write(lba, buf) || raw_read(lba, check) || memcmp(buf, check, 512))
		return -EIO;
	return 0;
}
