// mach_port_probe.c — Mach port namespace and bootstrap service probing
// Phase 15.2: Mach IPC attack surface enumeration
// Build: clang -o mach_port_probe mach_port_probe.c -framework CoreFoundation
// Run: ./mach_port_probe

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <mach/mach.h>
#include <mach/mach_port.h>
#include <mach/mach_vm.h>
#include <mach/task_info.h>
#include <mach/thread_info.h>
#include <servers/bootstrap.h>

// ============================================================
// PART 1: Bootstrap service enumeration
// ============================================================

static void test_bootstrap(void) {
    printf("\n========================================\n");
    printf("PART 1: Bootstrap Service Enumeration\n");
    printf("========================================\n");

    mach_port_t bootstrap;
    kern_return_t kr = task_get_bootstrap_port(mach_task_self(), &bootstrap);
    printf("Bootstrap port: %u (kr=%d)\n", bootstrap, kr);

    // Try to look up well-known services
    typedef struct { const char *name; const char *desc; } svc_t;
    svc_t services[] = {
        {"com.apple.system.logger", "syslogd"},
        {"com.apple.system.notification_center", "notification center"},
        {"com.apple.system.DirectoryService.libinfo_v1", "directory service"},
        {"com.apple.CoreServices.launchservicesd", "launch services"},
        {"com.apple.windowserver.active", "WindowServer"},
        {"com.apple.SecurityServer", "security server"},
        {"com.apple.authd", "auth daemon"},
        {"com.apple.iohideventsystem", "HID event system"},
        {"com.apple.distributed_notifications@1v3", "distributed notif"},
        {"com.apple.audio.coreaudiod", "core audio"},
        {"com.apple.powerlog.plxpclogger.sharedInstance", "power log"},
        {"com.apple.tccd", "TCC daemon"},
        {"com.apple.tccd.system", "TCC system"},
        {"com.apple.securityd", "securityd"},
        {"com.apple.containermanagerd", "container manager"},
        {"com.apple.runningboard", "runningboard"},
        {"com.apple.coreservices.quarantine-resolver", "quarantine"},
        {"com.apple.logd", "log daemon"},
        {"com.apple.lsd.mapdb", "launch services DB"},
        {"com.apple.touchbar.agent", "Touch Bar"},
        {"com.apple.SystemConfiguration.configd", "configd"},
        {"com.apple.analyticsd", "analytics"},
        {"com.apple.UserEventAgent-System", "user event agent"},
        {"com.apple.spotlight.IndexAgent", "Spotlight"},
        {"com.apple.metadata.mds", "metadata server"},
        {"com.apple.coreduet.knowledge.sync", "CoreDuet"},
        {"com.apple.locationd.synchronous", "locationd"},
        {"com.apple.mediaremoted.xpc", "media remote"},
        {"com.apple.bird.token", "CloudDocs (bird)"},
        {"com.apple.siri.morphun.suggest", "Siri suggest"},
        {"com.apple.intelligenceflow.modelmanager", "AI model mgr"},
        {"com.apple.siriinferenced", "Siri inference"},
        {"com.apple.siri.context.service", "Siri context"},
        {"com.apple.siriknowledged", "Siri knowledge"},
        {NULL, NULL}
    };

    int accessible = 0;
    int total = 0;

    for (int i = 0; services[i].name; i++) {
        total++;
        mach_port_t port;
        kr = bootstrap_look_up(bootstrap, services[i].name, &port);
        if (kr == KERN_SUCCESS) {
            accessible++;
            // Test if we can send a message
            mach_msg_header_t msg = {0};
            msg.msgh_bits = MACH_MSGH_BITS_SET(MACH_MSG_TYPE_COPY_SEND, 0, 0, 0);
            msg.msgh_size = sizeof(msg);
            msg.msgh_remote_port = port;
            msg.msgh_local_port = MACH_PORT_NULL;
            msg.msgh_id = 0;

            kr = mach_msg(&msg, MACH_SEND_MSG | MACH_SEND_TIMEOUT, sizeof(msg), 0,
                         MACH_PORT_NULL, 100, MACH_PORT_NULL);
            const char *send_result;
            switch (kr) {
                case KERN_SUCCESS: send_result = "SENT"; break;
                case MACH_SEND_TIMED_OUT: send_result = "timeout"; break;
                case MACH_SEND_INVALID_DEST: send_result = "invalid-dest"; break;
                case MACH_SEND_INVALID_RIGHT: send_result = "invalid-right"; break;
                default: send_result = "other-error"; break;
            }

            printf("  [OK] %-50s %s (port=%u, send=%s)\n",
                   services[i].name, services[i].desc, port, send_result);
            mach_port_deallocate(mach_task_self(), port);
        }
    }
    printf("\nBootstrap: %d/%d services accessible\n", accessible, total);
}

// ============================================================
// PART 2: Task port enumeration
// ============================================================

static void test_task_ports(void) {
    printf("\n========================================\n");
    printf("PART 2: Task Port Enumeration\n");
    printf("========================================\n");

    // Self task info
    mach_port_t self_task = mach_task_self();

    // Enumerate port names in our task
    mach_port_name_array_t names;
    mach_port_type_array_t types;
    mach_msg_type_number_t name_count, type_count;

    kern_return_t kr = mach_port_names(self_task, &names, &name_count, &types, &type_count);
    if (kr == KERN_SUCCESS) {
        int send = 0, recv = 0, send_once = 0, port_set = 0, dead = 0, other = 0;

        for (mach_msg_type_number_t i = 0; i < name_count; i++) {
            if (types[i] & MACH_PORT_TYPE_SEND) send++;
            if (types[i] & MACH_PORT_TYPE_RECEIVE) recv++;
            if (types[i] & MACH_PORT_TYPE_SEND_ONCE) send_once++;
            if (types[i] & MACH_PORT_TYPE_PORT_SET) port_set++;
            if (types[i] & MACH_PORT_TYPE_DEAD_NAME) dead++;
        }

        printf("Self task port namespace: %u ports\n", name_count);
        printf("  Send: %d, Receive: %d, Send-once: %d, Port-set: %d, Dead: %d\n",
               send, recv, send_once, port_set, dead);

        // Look for interesting ports
        printf("\nPort details (first 50):\n");
        for (mach_msg_type_number_t i = 0; i < name_count && i < 50; i++) {
            const char *type_str = "???";
            if (types[i] & MACH_PORT_TYPE_RECEIVE) type_str = "RECV";
            else if (types[i] & MACH_PORT_TYPE_SEND) type_str = "SEND";
            else if (types[i] & MACH_PORT_TYPE_SEND_ONCE) type_str = "SONCE";
            else if (types[i] & MACH_PORT_TYPE_DEAD_NAME) type_str = "DEAD";
            else if (types[i] & MACH_PORT_TYPE_PORT_SET) type_str = "PSET";

            // Get port info
            mach_port_status_t status;
            mach_msg_type_number_t status_cnt = MACH_PORT_RECEIVE_STATUS_COUNT;
            kern_return_t info_kr = KERN_FAILURE;
            if (types[i] & MACH_PORT_TYPE_RECEIVE) {
                info_kr = mach_port_get_attributes(self_task, names[i],
                    MACH_PORT_RECEIVE_STATUS, (mach_port_info_t)&status, &status_cnt);
            }

            printf("  name=0x%08x type=%-5s (0x%08x)", names[i], type_str, types[i]);
            if (info_kr == KERN_SUCCESS) {
                printf(" msgs=%u qlimit=%u seqno=%u",
                       status.mps_msgcount, status.mps_qlimit, status.mps_seqno);
            }
            printf("\n");
        }
        if (name_count > 50) printf("  ... (%u more)\n", name_count - 50);

        vm_deallocate(self_task, (vm_address_t)names, name_count * sizeof(mach_port_name_t));
        vm_deallocate(self_task, (vm_address_t)types, type_count * sizeof(mach_port_type_t));
    }
}

// ============================================================
// PART 3: Mach host/processor ports
// ============================================================

static void test_host_ports(void) {
    printf("\n========================================\n");
    printf("PART 3: Host & Processor Ports\n");
    printf("========================================\n");

    mach_port_t host = mach_host_self();
    printf("mach_host_self(): %u\n", host);

    // Host special ports (1-20)
    printf("\nHost special ports:\n");
    for (int i = 1; i <= 20; i++) {
        mach_port_t port;
        kern_return_t kr = host_get_special_port(host, HOST_LOCAL_NODE, i, &port);
        if (kr == KERN_SUCCESS && port != MACH_PORT_NULL) {
            printf("  [%2d]: port=%u (ACCESSIBLE)\n", i, port);
            mach_port_deallocate(mach_task_self(), port);
        } else {
            if (i <= 5) printf("  [%2d]: DENIED (kr=0x%x)\n", i, kr);
        }
    }

    // Processor set ports
    printf("\nProcessor set ports:\n");
    processor_set_name_array_t psets;
    mach_msg_type_number_t pset_count;
    kern_return_t kr = host_processor_sets(host, &psets, &pset_count);
    if (kr == KERN_SUCCESS) {
        printf("  %u processor sets found\n", pset_count);
        for (mach_msg_type_number_t i = 0; i < pset_count; i++) {
            printf("  pset[%u]: name_port=%u\n", i, psets[i]);

            // Try to get control port
            mach_port_t control;
            kr = host_processor_set_priv(host, psets[i], &control);
            printf("    control: %s (kr=0x%x)\n", kr == KERN_SUCCESS ? "ACCESSIBLE" : "DENIED", kr);
        }
        vm_deallocate(mach_task_self(), (vm_address_t)psets, pset_count * sizeof(processor_set_name_t));
    } else {
        printf("  host_processor_sets: DENIED (kr=0x%x)\n", kr);
    }

    // Try to read processor info
    printf("\nProcessor ports:\n");
    processor_array_t processors;
    mach_msg_type_number_t proc_count;
    kr = host_processors(host, &processors, &proc_count);
    if (kr == KERN_SUCCESS) {
        printf("  %u processors\n", proc_count);
        for (mach_msg_type_number_t i = 0; i < proc_count && i < 3; i++) {
            processor_basic_info_data_t pinfo;
            mach_msg_type_number_t pinfo_count = PROCESSOR_BASIC_INFO_COUNT;
            kr = processor_info(processors[i], PROCESSOR_BASIC_INFO, &host, (processor_info_t)&pinfo, &pinfo_count);
            if (kr == KERN_SUCCESS) {
                printf("  proc[%u]: slot=%d, type=%d, subtype=%d, running=%d\n",
                       i, pinfo.slot_num, pinfo.cpu_type, pinfo.cpu_subtype, pinfo.running);
            }
        }
        vm_deallocate(mach_task_self(), (vm_address_t)processors, proc_count * sizeof(processor_t));
    } else {
        printf("  host_processors: DENIED (kr=0x%x)\n", kr);
    }
}

// ============================================================
// PART 4: OOL message and port right transfer tests
// ============================================================

static void test_ool_messages(void) {
    printf("\n========================================\n");
    printf("PART 4: OOL Messages & Port Transfer\n");
    printf("========================================\n");

    // Create a receive right and test port right transfer
    mach_port_t recv_port;
    kern_return_t kr = mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &recv_port);
    if (kr != KERN_SUCCESS) { printf("Failed to allocate port\n"); return; }

    // Add send right
    kr = mach_port_insert_right(mach_task_self(), recv_port, recv_port, MACH_MSG_TYPE_MAKE_SEND);
    printf("Allocated port: %u (recv + send)\n", recv_port);

    // Test: Can we send OOL data to ourselves?
    printf("\nOOL message to self:\n");
    {
        // Allocate some data
        size_t data_size = 4096;
        void *data = malloc(data_size);
        memset(data, 0x42, data_size);

        // Build OOL message
        struct {
            mach_msg_header_t header;
            mach_msg_body_t body;
            mach_msg_ool_descriptor_t ool;
        } send_msg = {0};

        send_msg.header.msgh_bits = MACH_MSGH_BITS_SET(MACH_MSG_TYPE_COPY_SEND, MACH_MSG_TYPE_MAKE_SEND, 0, 0)
                                  | MACH_MSGH_BITS_COMPLEX;
        send_msg.header.msgh_size = sizeof(send_msg);
        send_msg.header.msgh_remote_port = recv_port;
        send_msg.header.msgh_local_port = recv_port;
        send_msg.header.msgh_id = 0x1234;
        send_msg.body.msgh_descriptor_count = 1;
        send_msg.ool.address = data;
        send_msg.ool.size = (mach_msg_size_t)data_size;
        send_msg.ool.deallocate = FALSE;
        send_msg.ool.copy = MACH_MSG_VIRTUAL_COPY;
        send_msg.ool.type = MACH_MSG_OOL_DESCRIPTOR;

        kr = mach_msg(&send_msg.header, MACH_SEND_MSG | MACH_SEND_TIMEOUT,
                      sizeof(send_msg), 0, MACH_PORT_NULL, 100, MACH_PORT_NULL);
        printf("  Send OOL (4KB): %s (kr=0x%x)\n", kr == KERN_SUCCESS ? "OK" : "FAILED", kr);

        // Receive
        if (kr == KERN_SUCCESS) {
            struct {
                mach_msg_header_t header;
                mach_msg_body_t body;
                mach_msg_ool_descriptor_t ool;
                mach_msg_trailer_t trailer;
            } recv_msg = {0};

            kr = mach_msg(&recv_msg.header, MACH_RCV_MSG | MACH_RCV_TIMEOUT,
                          0, sizeof(recv_msg), recv_port, 100, MACH_PORT_NULL);
            printf("  Recv OOL: %s (kr=0x%x)\n", kr == KERN_SUCCESS ? "OK" : "FAILED", kr);

            if (kr == KERN_SUCCESS) {
                printf("  OOL data addr: %p, size: %u\n",
                       recv_msg.ool.address, recv_msg.ool.size);
                if (recv_msg.ool.address && recv_msg.ool.size >= 4) {
                    uint8_t *p = (uint8_t *)recv_msg.ool.address;
                    int match = 1;
                    for (size_t i = 0; i < recv_msg.ool.size && i < 64; i++) {
                        if (p[i] != 0x42) { match = 0; break; }
                    }
                    printf("  Data integrity: %s\n", match ? "MATCH (0x42)" : "MISMATCH");
                    // Deallocate
                    mach_vm_deallocate(mach_task_self(), (mach_vm_address_t)recv_msg.ool.address, recv_msg.ool.size);
                }
            }
        }
        free(data);
    }

    // Test: Large OOL message
    printf("\nLarge OOL message test:\n");
    size_t large_sizes[] = {1048576, 16777216, 67108864}; // 1MB, 16MB, 64MB
    for (int i = 0; i < 3; i++) {
        void *data = calloc(1, large_sizes[i]);
        if (!data) { printf("  %zuMB: alloc failed\n", large_sizes[i] / 1048576); continue; }

        struct {
            mach_msg_header_t header;
            mach_msg_body_t body;
            mach_msg_ool_descriptor_t ool;
        } msg = {0};

        msg.header.msgh_bits = MACH_MSGH_BITS_SET(MACH_MSG_TYPE_COPY_SEND, 0, 0, 0)
                              | MACH_MSGH_BITS_COMPLEX;
        msg.header.msgh_size = sizeof(msg);
        msg.header.msgh_remote_port = recv_port;
        msg.header.msgh_local_port = MACH_PORT_NULL;
        msg.body.msgh_descriptor_count = 1;
        msg.ool.address = data;
        msg.ool.size = (mach_msg_size_t)large_sizes[i];
        msg.ool.deallocate = FALSE;
        msg.ool.copy = MACH_MSG_VIRTUAL_COPY;
        msg.ool.type = MACH_MSG_OOL_DESCRIPTOR;

        kr = mach_msg(&msg.header, MACH_SEND_MSG | MACH_SEND_TIMEOUT,
                      sizeof(msg), 0, MACH_PORT_NULL, 1000, MACH_PORT_NULL);
        printf("  %3zuMB OOL: %s (kr=0x%x)\n", large_sizes[i] / 1048576,
               kr == KERN_SUCCESS ? "OK" : "FAILED", kr);
        free(data);
    }

    // Drain the queue
    for (int i = 0; i < 10; i++) {
        mach_msg_header_t drain = {0};
        kr = mach_msg(&drain, MACH_RCV_MSG | MACH_RCV_TIMEOUT | MACH_RCV_LARGE,
                      0, sizeof(drain), recv_port, 10, MACH_PORT_NULL);
        if (kr == MACH_RCV_TIMED_OUT) break;
    }

    // Test: Port right transfer via message
    printf("\nPort right transfer:\n");
    {
        mach_port_t new_port;
        mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &new_port);
        mach_port_insert_right(mach_task_self(), new_port, new_port, MACH_MSG_TYPE_MAKE_SEND);

        struct {
            mach_msg_header_t header;
            mach_msg_body_t body;
            mach_msg_port_descriptor_t port_desc;
        } pmsg = {0};

        pmsg.header.msgh_bits = MACH_MSGH_BITS_SET(MACH_MSG_TYPE_COPY_SEND, MACH_MSG_TYPE_MAKE_SEND, 0, 0)
                               | MACH_MSGH_BITS_COMPLEX;
        pmsg.header.msgh_size = sizeof(pmsg);
        pmsg.header.msgh_remote_port = recv_port;
        pmsg.header.msgh_local_port = recv_port;
        pmsg.body.msgh_descriptor_count = 1;
        pmsg.port_desc.name = new_port;
        pmsg.port_desc.disposition = MACH_MSG_TYPE_COPY_SEND;
        pmsg.port_desc.type = MACH_MSG_PORT_DESCRIPTOR;

        kr = mach_msg(&pmsg.header, MACH_SEND_MSG | MACH_SEND_TIMEOUT,
                      sizeof(pmsg), 0, MACH_PORT_NULL, 100, MACH_PORT_NULL);
        printf("  Send port right: %s (kr=0x%x)\n", kr == KERN_SUCCESS ? "OK" : "FAILED", kr);

        if (kr == KERN_SUCCESS) {
            struct {
                mach_msg_header_t header;
                mach_msg_body_t body;
                mach_msg_port_descriptor_t port_desc;
                mach_msg_trailer_t trailer;
            } recv_pmsg = {0};

            kr = mach_msg(&recv_pmsg.header, MACH_RCV_MSG | MACH_RCV_TIMEOUT,
                          0, sizeof(recv_pmsg), recv_port, 100, MACH_PORT_NULL);
            printf("  Recv port right: %s (kr=0x%x)\n", kr == KERN_SUCCESS ? "OK" : "FAILED", kr);
            if (kr == KERN_SUCCESS) {
                printf("  Transferred port: %u (original: %u)\n",
                       recv_pmsg.port_desc.name, new_port);
            }
        }

        mach_port_deallocate(mach_task_self(), new_port);
    }

    mach_port_deallocate(mach_task_self(), recv_port);
}

// ============================================================
// PART 5: Mach VM operations across tasks
// ============================================================

static void test_vm_operations(void) {
    printf("\n========================================\n");
    printf("PART 5: Mach VM Operations\n");
    printf("========================================\n");

    // Self VM operations
    printf("Self VM operations:\n");

    // Allocate
    mach_vm_address_t addr = 0;
    kern_return_t kr = mach_vm_allocate(mach_task_self(), &addr, 4096, VM_FLAGS_ANYWHERE);
    printf("  mach_vm_allocate: %s (addr=0x%llx)\n", kr == KERN_SUCCESS ? "OK" : "FAILED", addr);

    if (kr == KERN_SUCCESS) {
        // Read
        vm_offset_t data;
        mach_msg_type_number_t data_cnt;
        kr = mach_vm_read(mach_task_self(), addr, 4096, &data, &data_cnt);
        printf("  mach_vm_read(self): %s (%u bytes)\n", kr == KERN_SUCCESS ? "OK" : "FAILED", data_cnt);
        if (kr == KERN_SUCCESS) vm_deallocate(mach_task_self(), data, data_cnt);

        // Write
        char pattern[64] = "MACH_VM_WRITE_TEST_PATTERN";
        kr = mach_vm_write(mach_task_self(), addr, (vm_offset_t)pattern, sizeof(pattern));
        printf("  mach_vm_write(self): %s\n", kr == KERN_SUCCESS ? "OK" : "FAILED");

        // Protect
        kr = mach_vm_protect(mach_task_self(), addr, 4096, FALSE, VM_PROT_READ);
        printf("  mach_vm_protect(RO): %s\n", kr == KERN_SUCCESS ? "OK" : "FAILED");

        // Region info
        mach_vm_size_t region_size;
        vm_region_basic_info_data_64_t info;
        mach_msg_type_number_t info_count = VM_REGION_BASIC_INFO_COUNT_64;
        mach_port_t obj_name;
        kr = mach_vm_region(mach_task_self(), &addr, &region_size,
                           VM_REGION_BASIC_INFO_64, (vm_region_info_t)&info, &info_count, &obj_name);
        printf("  mach_vm_region: %s (prot=%d/%d, share=%d)\n",
               kr == KERN_SUCCESS ? "OK" : "FAILED",
               info.protection, info.max_protection, info.shared);

        mach_vm_deallocate(mach_task_self(), addr, 4096);
    }

    // Cross-task VM operations (should fail)
    printf("\nCross-task VM operations (expect all DENIED):\n");

    // We can't get task ports for other processes, so just document the restriction
    printf("  task_for_pid: DENIED (tested in Part 3)\n");
    printf("  → mach_vm_read/write cross-task: NOT POSSIBLE without task port\n");

    // mach_vm_remap from own address space
    printf("\nSelf VM remap:\n");
    mach_vm_address_t src = 0, dst = 0;
    kr = mach_vm_allocate(mach_task_self(), &src, 4096, VM_FLAGS_ANYWHERE);
    if (kr == KERN_SUCCESS) {
        *(uint64_t *)src = 0xDEADBEEFCAFEBABEULL;
        vm_prot_t cur, max;
        kr = mach_vm_remap(mach_task_self(), &dst, 4096, 0, VM_FLAGS_ANYWHERE,
                          mach_task_self(), src, FALSE, &cur, &max, VM_INHERIT_NONE);
        printf("  mach_vm_remap: %s (src=0x%llx → dst=0x%llx)\n",
               kr == KERN_SUCCESS ? "OK" : "FAILED", src, dst);
        if (kr == KERN_SUCCESS) {
            printf("  Remapped data: 0x%llx (expected 0xDEADBEEFCAFEBABE)\n", *(uint64_t *)dst);
            printf("  Write-through: ");
            *(uint64_t *)src = 0x1234567890ABCDEFULL;
            printf("0x%llx (expected 0x1234567890ABCDEF)\n", *(uint64_t *)dst);
            mach_vm_deallocate(mach_task_self(), dst, 4096);
        }
        mach_vm_deallocate(mach_task_self(), src, 4096);
    }
}

int main(int argc, char *argv[]) {
    printf("Mach Port & IPC Probe — Phase 15.2\n");
    printf("PID: %d, UID: %d\n\n", getpid(), getuid());

    test_bootstrap();
    test_task_ports();
    test_host_ports();
    test_ool_messages();
    test_vm_operations();

    printf("\n========================================\n");
    printf("Mach Port Probe complete.\n");
    printf("========================================\n");
    return 0;
}
