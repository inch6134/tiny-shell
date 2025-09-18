// tsh.cc - A tiny shell with job control
// Implements a Unix-like shell supporting:
//   - Foreground and background jobs
//   - Builtins: quit, jobs, bg, fg
//   - Signal handling for SIGCHLD, SIGINT, SIGTSTP
//
// Based on the CS:APP tiny shell assignment
// Author: Alex Chang
//
#include <ctype.h>
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include "globals.h"
#include "helper-routines.h"
#include "jobs.h"

// global variables
static char prompt[] = "tsh> ";
int verbose = 0;

// function prototypes
void eval(char *cmdline);
int builtin_cmd(char **argv);
void do_bgfg(char **argv);
void waitfg(pid_t pid);

void sigchld_handler(int sig);
void sigtstp_handler(int sig);
void sigint_handler(int sig);

//
// main - The shell's main routine
//
int main(int argc, char **argv) {
  int emit_prompt = 1; // emit prompt (default)

  // Redirect stderr to stdout (so driver gets all output on stdout)
  dup2(1, 2);

  /* Parse the command line */
  char c;
  while ((c = getopt(argc, argv, "hvp")) != EOF) {
    switch (c) {
    case 'h': // print help message
      usage();
      break;
    case 'v': // emit additional diagnostic info
      verbose = 1;
      break;
    case 'p':          // don't print a prompt
      emit_prompt = 0; // handy for automatic testing
      break;
    default:
      usage();
    }
  }

  // Install signal handlers
  Signal(SIGINT, sigint_handler);   // ctrl-c
  Signal(SIGTSTP, sigtstp_handler); // ctrl-z
  Signal(SIGCHLD, sigchld_handler); // Terminated or stopped child
  Signal(SIGQUIT, sigquit_handler);

  // Initialize the job list
  initjobs(jobs);

  // shell's read/eval loop
  for (;;) {
    if (emit_prompt) {
      printf("%s", prompt);
      fflush(stdout);
    }

    char cmdline[MAXLINE];

    if ((fgets(cmdline, MAXLINE, stdin) == NULL) && ferror(stdin)) {
      app_error("fgets error");
    }
    // EOF (ctrl-d)?
    if (feof(stdin)) {
      fflush(stdout);
      exit(0);
    }

    eval(cmdline);
    fflush(stdout);
  }

  exit(0); // control never reaches here
}

/////////////////////////////////////////////////////////////////////////////
// eval - Evaluate the command line typed by the user
//
void eval(char *cmdline) {
  char *argv[MAXARGS];
  pid_t pid;

  // bg is TRUE if job should run in background
  int bg = parseline(cmdline, argv);
  if (argv[0] == NULL)
    return; /* ignore empty lines */

  sigset_t mask, prev;

  if (!builtin_cmd(argv)) {
    // block SIGCHLD to prevent race condition
    sigemptyset(&mask);
    sigaddset(&mask, SIGCHLD);
    sigprocmask(SIG_BLOCK, &mask, &prev);

    if ((pid = fork()) < 0) {
      unix_error("fork error");
    } else if (pid == 0) {
      sigprocmask(SIG_SETMASK, &prev, NULL);
      setpgid(0, 0);
      if (execve(argv[0], argv, environ) < 0) {
        printf("%s: Command not found\n", argv[0]);
        exit(1);
      }
    }

    // parent
    if (!bg) {
      addjob(jobs, pid, FG, cmdline);
      sigprocmask(SIG_SETMASK, &prev, NULL);
      waitfg(pid);
    } else {
      addjob(jobs, pid, BG, cmdline);
      sigprocmask(SIG_SETMASK, &prev, NULL);
      printf("[%d] (%d) %s", pid2jid(pid), pid, cmdline);
    }
  }
  return;
}

/////////////////////////////////////////////////////////////////////////////
// builtin_cmd - Execute built-in commands
//
int builtin_cmd(char **argv) {
  std::string cmd(argv[0]);

  if (cmd == "quit") {
    exit(0);
  } // exit tsh
  if (cmd == "&") {
    return 1;
  } // ignore singleton '&'
  if (cmd == "jobs") {
    listjobs(jobs);
    return 1;
  } // list running jobs - from jobs.cc
  if (cmd == "bg" || cmd == "fg") {
    do_bgfg(argv);
    return 1;
  } // execute do_bgfg
  return 0; /* not a builtin command */
}

/////////////////////////////////////////////////////////////////////////////
// do_bgfg - Execute the builtin bg and fg commands
//
void do_bgfg(char **argv) {
  struct job_t *jobp = NULL;

  if (argv[1] == NULL) {
    printf("%s command requires PID or %%jobid argument\n", argv[0]);
    return;
  }

  // Parse PID or jobid
  if (isdigit(argv[1][0])) {
    pid_t pid = atoi(argv[1]);
    if (!(jobp = getjobpid(jobs, pid))) {
      printf("(%d): No such process\n", pid);
      return;
    }
  } else if (argv[1][0] == '%') {
    int jid = atoi(&argv[1][1]);
    if (!(jobp = getjobjid(jobs, jid))) {
      printf("%s: No such job\n", argv[1]);
      return;
    }
  } else {
    printf("%s: argument must be a PID or %%jobid\n", argv[0]);
    return;
  }

  std::string cmd(argv[0]);

  const int PID = jobp->pid;

  if (cmd == "bg") {
    // do BG builtin
    jobp->state = BG;
    kill(-PID, SIGCONT);
    printf("[%d] (%d) %s", jobp->jid, PID, jobp->cmdline);
  }

  if (cmd == "fg") {
    jobp->state = FG;
    kill(-PID, SIGCONT);
    waitfg(PID);
  }

  return;
}

/////////////////////////////////////////////////////////////////////////////
// waitfg - Block until process pid is no longer the foreground process
//
void waitfg(pid_t pid) {
  job_t *j = getjobpid(jobs, pid);

  if (!j)
    return;

  while (pid == fgpid(jobs)) {
    usleep(100000);
  }
  return;
}

// Signal handlers

/////////////////////////////////////////////////////////////////////////////
// sigchld_handler - Reap terminated or stopped children
//
void sigchld_handler(int sig) {
  int status;
  pid_t pid;
  job_t *job;
  int old_errno = errno;

  // Reap all available zombie children
  while ((pid = waitpid(-1, &status, WNOHANG | WUNTRACED)) > 0) {
    job = getjobpid(jobs, pid);
    if (job == NULL)
      continue; // skip if job not found

    if (WIFSTOPPED(status)) { // stopped by signal
      int stopsig = WSTOPSIG(status);
      printf("Job [%d] (%d) stopped by signal %d\n", job->jid, pid, stopsig);
      job->state = ST;
      fflush(stdout);
    } else if (WIFSIGNALED(status)) { // terminated by signal
      int termsig = WTERMSIG(status);
      printf("Job [%d] (%d) terminated by signal %d\n", job->jid, pid, termsig);
      deletejob(jobs, pid);
      fflush(stdout);
    } else if (WIFEXITED(status)) { // normal exit
      deletejob(jobs, pid);
    }
  }
  errno = old_errno;
  return;
}

/////////////////////////////////////////////////////////////////////////////
// sigint_handler - Handle ctrl-c
//
void sigint_handler(int sig) {
  pid_t pid = fgpid(jobs);
  if (pid > 0) {
    kill(-pid, sig);
  }
}

/////////////////////////////////////////////////////////////////////////////
// sigtstp_handler - Handle ctrl-z
//
void sigtstp_handler(int sig) {
  pid_t pid = fgpid(jobs);
  if (pid > 0) {
    kill(-pid, sig);
  }
}
