#include "call.h"

const char *HD = "HD";

static int load_inode(int fd, int i_number, inode *out_inode) {
    off_t offset = I_OFFSET + (off_t)i_number * sizeof(inode);
    ssize_t ret = pread(fd, out_inode, sizeof(inode), offset);
    if (ret != sizeof(inode)) return -1;
    return 0;
}

static off_t get_data_block_physical_offset(int fd, inode *ip, int logical_block_idx) {
    int p_blk_num = -1;
    if (logical_block_idx < 2) {
        p_blk_num = ip->direct_blk[logical_block_idx];
    } else {
        int indirect_blk_pbn = ip->indirect_blk;
        if (indirect_blk_pbn == -1) return -1;
        int indirect_buffer[BLK_SIZE / sizeof(int)];
        off_t indirect_offset = D_OFFSET + (off_t)indirect_blk_pbn * BLK_SIZE;
        ssize_t ret = pread(fd, indirect_buffer, sizeof(indirect_buffer), indirect_offset);
        if (ret != sizeof(indirect_buffer)) return -1;
        p_blk_num = indirect_buffer[logical_block_idx - 2];
    }
    if (p_blk_num == -1 || p_blk_num == 0) return -1;
    return D_OFFSET + (off_t)p_blk_num * BLK_SIZE;
}

int open_t(char *pathname){

    if (pathname == NULL || pathname[0] != '/') return -1;
    int fd = open(HD, O_RDONLY);
    if (fd < 0) return -1;
    char *path_copy = strdup(pathname);
    if (!path_copy) {
        close(fd);
        return -1;
    }
    int curr_inode_num = 0;
    inode curr_inode;
    if (load_inode(fd, curr_inode_num, &curr_inode) < 0) {
        free(path_copy);
        close(fd);
        return -1;
    }
    char *token = strtok(path_copy, "/");
    while (token != NULL) {
        if (curr_inode.f_type != DIR) {
            free(path_copy);
            close(fd);
            return -1;
        }
        int found = 0;
        int next_inode_num = -1;
        for (int i = 0; i < curr_inode.blk_number; i++) {
            off_t phy_offset = get_data_block_physical_offset(fd, &curr_inode, i);
            if (phy_offset == -1) continue;
            char block_buf[BLK_SIZE];
            if (pread(fd, block_buf, BLK_SIZE, phy_offset) != BLK_SIZE) break;
            DIR_NODE *dir_entries = (DIR_NODE *)block_buf;
            int num_entries = BLK_SIZE / sizeof(DIR_NODE);
            for (int j = 0; j < num_entries; j++) {
                if (strcmp(dir_entries[j].f_name, token) == 0) {
                    next_inode_num = dir_entries[j].i_number;
                    found = 1;
                    break;
                }
            }
            if (found) break;
        }
        if (!found) {
            free(path_copy);
            close(fd);
            return -1;
        }
        curr_inode_num = next_inode_num;
        if (load_inode(fd, curr_inode_num, &curr_inode) < 0) {
            free(path_copy);
            close(fd);
            return -1;
        }
        token = strtok(NULL, "/");
    }
    free(path_copy);
    close(fd);
    return curr_inode_num;
}


int read_t(int i_number, int offset, void *buf, int count)
{
    if (i_number < 0 || count < 0 || offset < 0) return -1;
    int fd = open(HD, O_RDONLY);
    if (fd < 0) return -1;
    inode ip;
    if (load_inode(fd, i_number, &ip) < 0) {
        close(fd);
        return -1;
    }
    if (offset >= ip.f_size) {
        close(fd);
        return 0;
    }
    if (offset + count > ip.f_size) {
        count = ip.f_size - offset;
    }
    int read_count = 0;
    int current_offset = offset;
    char *out_buf = (char *)buf;
    while (read_count < count) {
        int logical_blk_idx = current_offset / BLK_SIZE;
        int offset_in_blk = current_offset % BLK_SIZE;
        int to_read = BLK_SIZE - offset_in_blk;
        if (to_read > (count - read_count)) {
            to_read = count - read_count;
        }
        off_t phy_block_addr = get_data_block_physical_offset(fd, &ip, logical_blk_idx);
        if (phy_block_addr == -1) break;
        ssize_t r = pread(fd, out_buf + read_count, to_read, phy_block_addr + offset_in_blk);
        if (r <= 0) break;
        read_count += r;
        current_offset += r;
    }
    close(fd);
    return read_count;
}
