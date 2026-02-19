#include "kernel.h"

int proc_create_vm(struct Kernel* kernel, int size) {
  if (size > VIRTUAL_SPACE_SIZE) {
    return -1;
  }
  int pid = -1;
  for (int i = 0; i < MAX_PROCESS_NUM; i++) {
    if (kernel->running[i] == 0) {
      pid = i;
      break;
    }
  }
  if (pid == -1) return -1;
  int num_pages_needed = (size + PAGE_SIZE - 1) / PAGE_SIZE;
  int total_kernel_pages = KERNEL_SPACE_SIZE / PAGE_SIZE;
  if (kernel->allocated_pages + num_pages_needed > total_kernel_pages) {
    return -1;
  }
  kernel->mm[pid].size = size;
  kernel->mm[pid].page_table = (struct PageTable*)malloc(sizeof(struct PageTable));
  kernel->mm[pid].page_table->ptes = (struct PTE*)malloc(sizeof(struct PTE) * num_pages_needed);
  for (int i = 0; i < num_pages_needed; i++) {
    kernel->mm[pid].page_table->ptes[i].PFN = -1;
    kernel->mm[pid].page_table->ptes[i].present = 0;
  }
  kernel->allocated_pages += num_pages_needed;
  kernel->running[pid] = 1;
  return pid;
}

int vm_read(struct Kernel* kernel, int pid, char* addr, int size, char* buf) {
  int v_addr_start = (int)(long)addr;
  int v_addr_end = v_addr_start + size;
  if (v_addr_end > kernel->mm[pid].size) {
    return -1;
  }
  int current_v_addr = v_addr_start;
  int bytes_read = 0;
  while (current_v_addr < v_addr_end) {
    int page_idx = current_v_addr / PAGE_SIZE;
    int offset = current_v_addr % PAGE_SIZE;
    int bytes_to_process = min(PAGE_SIZE - offset, size - bytes_read);
    struct PTE* pte = &kernel->mm[pid].page_table->ptes[page_idx];
    if (pte->present == 0) {
      int found_pfn = -1;
      int total_kernel_pages = KERNEL_SPACE_SIZE / PAGE_SIZE;
      for (int k = 0; k < total_kernel_pages; k++) {
        if (kernel->occupied_pages[k] == 0) {
          found_pfn = k;
          break;
        }
      }
      if (found_pfn == -1) return -1;
      kernel->occupied_pages[found_pfn] = 1;
      pte->PFN = found_pfn;
      pte->present = 1;
    }
    char* physical_addr_ptr = kernel->space + (pte->PFN * PAGE_SIZE) + offset;
    memcpy(buf + bytes_read, physical_addr_ptr, bytes_to_process);
    bytes_read += bytes_to_process;
    current_v_addr += bytes_to_process;
  }
  return 0;
}

int vm_write(struct Kernel* kernel, int pid, char* addr, int size, char* buf) {
  int v_addr_start = (int)(long)addr;
  int v_addr_end = v_addr_start + size;
  if (v_addr_end > kernel->mm[pid].size) {
    return -1;
  }
  int current_v_addr = v_addr_start;
  int bytes_written = 0;
  while (current_v_addr < v_addr_end) {
    int page_idx = current_v_addr / PAGE_SIZE;
    int offset = current_v_addr % PAGE_SIZE;
    int bytes_to_process = min(PAGE_SIZE - offset, size - bytes_written);
    struct PTE* pte = &kernel->mm[pid].page_table->ptes[page_idx];
    if (pte->present == 0) {
      int found_pfn = -1;
      int total_kernel_pages = KERNEL_SPACE_SIZE / PAGE_SIZE;
      for (int k = 0; k < total_kernel_pages; k++) {
        if (kernel->occupied_pages[k] == 0) {
          found_pfn = k;
          break;
        }
      }
      if (found_pfn == -1) return -1;
      kernel->occupied_pages[found_pfn] = 1;
      pte->PFN = found_pfn;
      pte->present = 1;
    }
    char* physical_addr_ptr = kernel->space + (pte->PFN * PAGE_SIZE) + offset;
    memcpy(physical_addr_ptr, buf + bytes_written, bytes_to_process);
    bytes_written += bytes_to_process;
    current_v_addr += bytes_to_process;
  }
  return 0;
}

int proc_exit_vm(struct Kernel* kernel, int pid) {
  if (pid < 0 || pid >= MAX_PROCESS_NUM || kernel->running[pid] == 0) {
    return -1;
  }
  struct MMStruct* mm = &kernel->mm[pid];
  int num_pages = (mm->size + PAGE_SIZE - 1) / PAGE_SIZE;
  for (int i = 0; i < num_pages; i++) {
    if (mm->page_table->ptes[i].present == 1) {
      int pfn = mm->page_table->ptes[i].PFN;
      kernel->occupied_pages[pfn] = 0;
    }
  }
  kernel->allocated_pages -= num_pages;
  free(mm->page_table->ptes);
  free(mm->page_table);
  mm->page_table = NULL;
  kernel->running[pid] = 0;
  return 0;
}
