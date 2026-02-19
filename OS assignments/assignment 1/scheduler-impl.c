#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "queue.h"

void outprint(int time_x, int time_y, int pid, int arrival_time, int remaining_time);

typedef struct {
    int pid;
    int arrival;
    int remaining;
    int qlevel;
    int allot_left;
    int in_queue;
} PCB;

static int find_index_by_pid(PCB* pcbs, int n, int pid) {
    for (int i = 0; i < n; i++) if (pcbs[i].pid == pid) return i;
    return -1;
}

static void clear_all_queues(LinkedQueue** Q, int queue_num) {
    for (int q = 0; q < queue_num; q++) {
        Q[q]->next = NULL;
    }
}

static void enqueue_pid(LinkedQueue* q, PCB* p) {
    Process proc;
    memset(&proc, 0, sizeof(Process));
    proc.process_id = p->pid;
    proc.arrival_time = p->arrival;
    EnQueue(q, proc);
    p->in_queue = 1;
}

void scheduler(Process* proc, LinkedQueue** ProcessQueue, int proc_num, int queue_num, int period){
    int clock = 0;
    int finished = 0;
    int last_reset = 0;

    PCB* pcbs = (PCB*)malloc(sizeof(PCB) * proc_num);
    for (int i = 0; i < proc_num; i++) {
        pcbs[i].pid        = proc[i].process_id;
        pcbs[i].arrival    = proc[i].arrival_time;
        pcbs[i].remaining  = proc[i].execution_time;
        pcbs[i].qlevel     = queue_num - 1;
        pcbs[i].allot_left = ProcessQueue[queue_num - 1]->allotment_time;
        pcbs[i].in_queue   = 0;
    }

    while (finished < proc_num) {
        int arrivals[proc_num], acount=0;
        for (int i = 0; i < proc_num; i++) {
            if (pcbs[i].arrival <= clock && pcbs[i].remaining > 0 && pcbs[i].in_queue == 0) {
                arrivals[acount++] = pcbs[i].pid;
            }
        }
        for (int i=1;i<acount;i++){
            int key=arrivals[i], j=i-1;
            while(j>=0 && arrivals[j]>key){ arrivals[j+1]=arrivals[j]; j--; }
            arrivals[j+1]=key;
        }
        for (int i=0;i<acount;i++){
            int idx=find_index_by_pid(pcbs,proc_num,arrivals[i]);
            pcbs[idx].qlevel=queue_num-1;
            pcbs[idx].allot_left=ProcessQueue[queue_num-1]->allotment_time;
            enqueue_pid(ProcessQueue[queue_num-1],&pcbs[idx]);
        }

        if (period > 0 && (clock - last_reset) >= period) {
            clear_all_queues(ProcessQueue, queue_num);
            int alive[proc_num], ac=0;
            for (int i = 0; i < proc_num; i++) {
                if (pcbs[i].remaining > 0) alive[ac++]=pcbs[i].pid;
            }
            for (int i=1;i<ac;i++){
                int key=alive[i], j=i-1;
                while(j>=0 && alive[j]>key){ alive[j+1]=alive[j]; j--; }
                alive[j+1]=key;
            }
            for (int i=0;i<ac;i++){
                int idx=find_index_by_pid(pcbs,proc_num,alive[i]);
                pcbs[idx].qlevel=queue_num-1;
                pcbs[idx].allot_left=ProcessQueue[queue_num-1]->allotment_time;
                enqueue_pid(ProcessQueue[queue_num-1],&pcbs[idx]);
            }
            last_reset = clock;
        }

        int qsel = -1;
        for (int q = queue_num - 1; q >= 0; q--) {
            if (!IsEmptyQueue(ProcessQueue[q])) { qsel = q; break; }
        }

        if (qsel == -1) {
            clock++;
            continue;
        }

        Process scheduled = DeQueue(ProcessQueue[qsel]);
        int idx = find_index_by_pid(pcbs, proc_num, scheduled.process_id);
        PCB* p = &pcbs[idx];
        p->in_queue = 0;

        int slice = ProcessQueue[qsel]->time_slice;
        int run = (p->remaining < slice) ? p->remaining : slice;

        int next_reset = last_reset + period;
        if (period > 0 && clock + run > next_reset) {
            run = next_reset - clock;
        }

        int start = clock;
        int end   = clock + run;
        p->remaining -= run;
        p->allot_left -= run;
        if (p->allot_left < 0) p->allot_left = 0;
        clock = end;

        outprint(start, end, p->pid, p->arrival, p->remaining);

        if (p->remaining == 0) {
            finished++;
        } else {
            if (p->allot_left == 0 && p->qlevel > 0) {
                p->qlevel--;
                p->allot_left = ProcessQueue[p->qlevel]->allotment_time;
                enqueue_pid(ProcessQueue[p->qlevel], p);
            } else {
                enqueue_pid(ProcessQueue[p->qlevel], p);
            }
        }
    }

    free(pcbs);
}
