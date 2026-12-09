/*
 * ti/proc.c
 */
#include <ti/module.t.h>
#include <ti/proc.h>
#include <ti.h>
#include <util/fx.h>

enum {
    PROC_CLOSED_PROCESS = 1 << 0,
    PROC_CLOSED_STDOUT  = 1 << 1,
    PROC_CLOSED_ALL     = PROC_CLOSED_PROCESS | PROC_CLOSED_STDOUT,
};

static void proc__alloc_buf(
        uv_handle_t *handle,
        size_t sugsz,
        uv_buf_t *uv_buf)
{
    ti_proc_t *proc = handle->data;
    buf_t *buf = &proc->buf;

    if (!buf->len && buf->cap != sugsz)
    {
        free(buf->data);
        buf->data = malloc(sugsz);
        if (buf->data == NULL)
        {
            log_error(EX_MEMORY_S);
            uv_buf->base = NULL;
            uv_buf->len = 0;
            return;
        }
        buf->cap = sugsz;
        buf->len = 0;
    }

    uv_buf->base = buf->data + buf->len;
    uv_buf->len = buf->cap - buf->len;
}

static void proc__maybe_finish(ti_proc_t *proc)
{
    if (proc->closed_flags != PROC_CLOSED_ALL)
        return;

    /* Both the child process and stdout pipe are completely done */
    free(proc->buf.data);
    buf_init(&proc->buf);

    ti_module_on_exit(proc->module);
}

static void proc__on_child_stdout_close(uv_handle_t *handle)
{
    ti_proc_t *proc = handle->data;
    proc->closed_flags |= PROC_CLOSED_STDOUT;
    proc__maybe_finish(proc);
}

static void proc__on_child_stdin_close(uv_handle_t *handle)
{
    ti_proc_t *proc = handle->data;
    proc->closed_flags |= PROC_CLOSED_PROCESS;
    proc__maybe_finish(proc);
}

static void proc__on_process_close(uv_process_t *process)
{
    ti_proc_t *proc = process->data;
    /* Only close stdin here; stdout stays open until UV_EOF */
    uv_close((uv_handle_t *)&proc->child_stdin, proc__on_child_stdin_close);
}

void proc__on_data(uv_stream_t *uvstream, ssize_t n, const uv_buf_t *uv_buf)
{
    ti_proc_t *proc = uvstream->data;
    buf_t *buf = &proc->buf;
    ti_pkg_t *pkg;
    size_t offset = 0;
    size_t total_sz;
    (void) uv_buf;

    if (n < 0)
    {
        if (n == UV_EOF)
            log_debug(
                    "module `%s` on data: %s",
                    proc->module->name->str,
                    uv_strerror(n));
        else
            log_warning(
                    "module `%s` on data: %s",
                    proc->module->name->str,
                    uv_strerror(n));
        uv_close((uv_handle_t *)uvstream, proc__on_child_stdout_close);
        return;
    }

    if (n == 0)
        return;

    buf->len += (size_t) n;

    while (buf->len - offset >= sizeof(ti_pkg_t))
    {
        pkg = (ti_pkg_t *)(buf->data + offset);
        if (!ti_pkg_check(pkg))
        {
            log_error(
                    "invalid package (type=%u invert=%u size=%u) "
                    "from module `%s`",
                    pkg->tp, pkg->ntp, pkg->n, proc->module->name->str);
            buf->len = 0;
            return;
        }

        total_sz = sizeof(ti_pkg_t) + pkg->n;
        if (buf->len - offset < total_sz)
        {
            size_t needed = offset + total_sz;
            if (buf->cap < needed)
            {
                char *tmp = realloc(buf->data, needed);
                if (!tmp)
                {
                    log_error(EX_MEMORY_S);
                    return;
                }
                buf->data = tmp;
                buf->cap = needed;
            }
            break;
        }

        ti_module_on_pkg(proc->module, pkg);
        offset += total_sz;
    }

    buf->len -= offset;
    if (offset > 0 && buf->len > 0)
        memmove(buf->data, buf->data + offset, buf->len);
}

static void proc__on_exit(
        uv_process_t *process,
        int64_t exit_status,
        int term_signal)
{
    ti_proc_t *proc = process->data;

    process->pid = 0;

    if (exit_status)
    {
        log_error(
            "module `%s` has been stopped (%d) with exit status: %"PRId64,
            proc->module->name->str, term_signal, exit_status);
    }
    else
    {
        log_info(
            "module `%s` has been stopped (%d) with exit status: %"PRId64,
            proc->module->name->str, term_signal, exit_status);
    }

    uv_close((uv_handle_t *)process, (uv_close_cb) proc__on_process_close);
}

void ti_proc_init(ti_proc_t *proc, ti_module_t *module)
{
    memset(proc, 0, sizeof(ti_proc_t));

    proc->module = module;

    proc->options.stdio_count = 3;
    proc->options.stdio = proc->child_stdio;

    proc->child_stdio[0].flags = UV_CREATE_PIPE | UV_READABLE_PIPE;
    proc->child_stdio[0].data.stream = (uv_stream_t *)&proc->child_stdin;

    proc->child_stdio[1].flags = UV_CREATE_PIPE | UV_WRITABLE_PIPE;
    proc->child_stdio[1].data.stream = (uv_stream_t *)&proc->child_stdout;

    proc->child_stdio[2].flags = UV_INHERIT_FD;
    proc->child_stdio[2].data.fd = 2;

    proc->options.file = ti_module_is_py(module)
            ? ti.cfg->python_interpreter
            : module->file;

    proc->options.args = module->args;
    proc->options.exit_cb = (uv_exit_cb) proc__on_exit;

    proc->child_stdin.data = proc;
    proc->child_stdout.data = proc;
    proc->process.data = proc;
}

/*
 * Return 0 on success or a libuv error when failed with the exception of when
 * this is a Python module and the Python interpreter is not found. In that
 * last case, TI_MODULE_STAT_PY_INTERPRETER_NOT_FOUND is returned.
 */
int ti_proc_load(ti_proc_t *proc)
{
    int rc;

    if (ti_module_is_py(proc->module))
    {
        if (!fx_file_exist(proc->options.file))
            return TI_MODULE_STAT_PY_INTERPRETER_NOT_FOUND;
        if (!fx_file_exist(ti_module_py_fn(proc->module)))
            return UV_ENOENT;  /* no such file or directory */
    }
    else if (!fx_file_exist(proc->options.file))
        return UV_ENOENT;  /* no such file or directory */

    proc->closed_flags = 0;
    rc = uv_pipe_init(ti.loop, &proc->child_stdin, 1);
    if (rc)
        goto fail0;

    rc = uv_pipe_init(ti.loop, &proc->child_stdout, 1);
    if (rc)
        goto fail1;

    rc = uv_spawn(ti.loop, &proc->process, &proc->options);
    if (rc)
        goto fail2;

    rc = uv_read_start(
            (uv_stream_t *)&proc->child_stdout,
            (uv_alloc_cb) proc__alloc_buf,
            (uv_read_cb) proc__on_data);
    if (rc)
    {
        /* Process is already spawned; exit_cb will clean up handles,
           or prevent ti_module_on_exit from firing on a failed load */
        proc->process.exit_cb = NULL;
        (void) uv_kill(proc->process.pid, SIGTERM);
        uv_close((uv_handle_t *)&proc->process, NULL);
        goto fail2;
    }

    proc->module->status = TI_MODULE_STAT_RUNNING;
    proc->module->flags |= TI_MODULE_FLAG_IN_USE;
    return 0;

fail2:
    uv_close((uv_handle_t *)&proc->child_stdout, NULL);
fail1:
    uv_close((uv_handle_t *)&proc->child_stdin, NULL);
fail0:
    return rc;
}
