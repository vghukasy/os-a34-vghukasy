#include "kernel/types.h"
#include "user/user.h"

#define MAXTHREADS 8
#define STACKSIZE 8192

void thread_exit(void) __attribute__((noreturn));

enum threadstate { UNUSED, RUNNABLE, RUNNING, EXITED };

struct context { uint64 ra, sp, s0, s1, s2, s3, s4, s5, s6, s7, s8, s9, s10, s11; };

struct thread {
  enum threadstate state;
  struct context context;
  char stack[STACKSIZE] __attribute__((aligned(16)));
  void (*function)(void *);
  void *argument;
};

struct mutex { int locked; };

extern void thread_switch(struct context *old, struct context *new);

static struct thread threads[MAXTHREADS];
static int current_thread;

void
thread_init(void)
{
  current_thread = 0;
  threads[0].state = RUNNING;
}

static void
thread_start(void)
{
  struct thread *thread = &threads[current_thread];
  thread->function(thread->argument);
  thread_exit();
}

int
thread_create(void (*fn)(void *), void *arg)
{
  for (int id = 1; id < MAXTHREADS; id++) {
    if (threads[id].state == UNUSED) {
      threads[id].function = fn;
      threads[id].argument = arg;
      memset(&threads[id].context, 0, sizeof(threads[id].context));
      threads[id].context.ra = (uint64)thread_start;
      threads[id].context.sp = (uint64)threads[id].stack + STACKSIZE;
      threads[id].state = RUNNABLE;
      return id;
    }
  }
  return -1;
}

void
thread_yield(void)
{
  for (int offset = 1; offset < MAXTHREADS; offset++) {
    int candidate = (current_thread + offset) % MAXTHREADS;
    if (threads[candidate].state == RUNNABLE) {
      int previous = current_thread;
      if (threads[previous].state == RUNNING) {
        threads[previous].state = RUNNABLE;
      }

      threads[candidate].state = RUNNING;
      current_thread = candidate;
      thread_switch(&threads[previous].context, &threads[candidate].context);
      
      return;
    }
  }
}

void
thread_exit(void)
{
  threads[current_thread].state = EXITED;
  thread_yield();
  for(;;)
    ;
}

int
thread_join(int tid)
{
  if (tid < 0 || tid >= MAXTHREADS || tid == current_thread) {
    return -1;
  }

  if (threads[tid].state == UNUSED) {
    return -1;
  }

  while (threads[tid].state != EXITED) {
    thread_yield();
  }

  threads[tid].state = UNUSED;
  return 0;
}

int
thread_self(void)
{
  return current_thread;
}

void
mutex_lock(struct mutex *m)
{
  while (__sync_lock_test_and_set(&m->locked, 1)) {
    thread_yield();
  }
}

void
mutex_unlock(struct mutex *m)
{
  __sync_lock_release(&m->locked);
}