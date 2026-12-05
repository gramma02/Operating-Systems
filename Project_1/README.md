# SJF Process Scheduler

Operating Systems (ECE318), University of Thessaly, 2023.

A variation of Shortest Job First for the course's scheduler virtual machine. Each task's next CPU burst is predicted with an exponential average, and a "goodness" score combines the predicted burst with time spent waiting in the run queue, to avoid starvation.

- `schedule.c`, `schedule.h`: the scheduler
- `analizer.c`: reads the VM output and computes completion times and the average
- `Analysis`: results for SJF with and without the waiting factor
- `*.conf`: test workloads

Built on the course-provided Scheduler_VM (not included).

Authors: Petros Grammatikou, Giannis
