--TEST--
FFI/JIT 075: guard ids stay stable across preload, workers and one SHM
--EXTENSIONS--
ffi
opcache
zend_test
--SKIPIF--
<?php
if (PHP_OS_FAMILY === 'Windows') die('skip not for Windows');
?>
--INI--
ffi.enable=1
opcache.enable=1
opcache.enable_cli=1
opcache.protect_memory=1
opcache.preload={PWD}/075_guard_id_preload.inc
opcache.file_cache_only=0
ffi.preload={PWD}/075_guard_id.h
;opcache.jit=tracing
opcache.jit_hot_loop=1
opcache.jit_hot_func=0
opcache.jit_hot_return=0
opcache.jit_hot_side_exit=0
--FILE--
<?php
function field_sum($first, $second) {
    $x = 0;
    for ($i = 0; $i < 5; $i++) {
        $x += $first->a + $second->a;
    }
    return $x;
}

function check_id($id, $label) {
    if (!is_int($id) || $id < 0x10000) {
        echo "$label id is unset or collides with a builtin\n";
        return false;
    }
    return true;
}

$scope = FFI::scope("JIT_GUARD");
$ab = $scope->new("jit_guard_ab");
$ba = $scope->new("jit_guard_ba");
$ab->a = 2;
$ab->b = 20;
$ba->b = 30;
$ba->a = 3;
$id_ab = zend_test_ffi_guard_id($ab);
$id_ba = zend_test_ffi_guard_id($ba);

$load = FFI::scope("JIT_GUARD_LOAD");
$loaded = $load->new("jit_load_ab");
$id_load = zend_test_ffi_guard_id($loaded);

$shm_code = "typedef struct { int32_t a; int32_t b; } shm_ab;";
$shm = FFI::cdef($shm_code);
$shm_val = $shm->new("shm_ab");
$id_shm = zend_test_ffi_guard_id($shm_val);
$shm_again = FFI::cdef($shm_code);
$id_shm_again = zend_test_ffi_guard_id($shm_again->new("shm_ab"));

$ok = check_id($id_ab, "preload ab")
    && check_id($id_ba, "preload ba")
    && check_id($id_load, "opcache.preload")
    && check_id($id_shm, "shm");
if ($id_ab === $id_ba || $id_ab === $id_load || $id_ab === $id_shm
    || $id_ba === $id_load || $id_ba === $id_shm || $id_load === $id_shm) {
    echo "distinct types share a guard id\n";
    $ok = false;
}
if ($id_shm !== $id_shm_again) {
    echo "shm type id changed on the second lookup\n";
    $ok = false;
}

var_dump(field_sum($ab, $ba));

$id_file = __DIR__ . "/075_guard_id.tmp";
@unlink($id_file);
$libc = FFI::cdef("int fork(void); int waitpid(int pid, int *status, int options); void _exit(int status);");
$status = $libc->new("int");
flush();
$pid = $libc->fork();
if ($pid < 0) {
    echo "fork failed\n";
    $ok = false;
} elseif ($pid === 0) {
    $worker_code = "typedef struct { int32_t b; int32_t a; } jit_worker_ba;";
    $worker = FFI::cdef($worker_code);
    $value = $worker->new("jit_worker_ba");
    $id_worker = zend_test_ffi_guard_id($value);
    $scope = FFI::scope("JIT_GUARD");
    $load = FFI::scope("JIT_GUARD_LOAD");
    $shm = FFI::cdef($shm_code);
    $reason = "";
    if (zend_test_ffi_guard_id($scope->new("jit_guard_ab")) !== $id_ab) {
        $reason = "worker saw a different ffi.preload id";
    } elseif (zend_test_ffi_guard_id($scope->new("jit_guard_ba")) !== $id_ba) {
        $reason = "worker saw a different ffi.preload id";
    } elseif (zend_test_ffi_guard_id($load->new("jit_load_ab")) !== $id_load) {
        $reason = "worker saw a different opcache.preload id";
    } elseif (zend_test_ffi_guard_id($shm->new("shm_ab")) !== $id_shm) {
        $reason = "worker saw a different SHM id";
    } elseif ($id_worker === $id_ab || $id_worker === $id_ba || $id_worker === $id_load || $id_worker === $id_shm) {
        $reason = "worker SHM id collided with an existing type";
    }
    file_put_contents($id_file, $reason === "" ? (string) $id_worker : $reason);
    $libc->_exit($reason === "" ? 0 : 1);
}

if ($pid > 0) {
    $libc->waitpid($pid, FFI::addr($status), 0);
}
$worker_note = is_file($id_file) ? file_get_contents($id_file) : "";
@unlink($id_file);
$raw_status = $status->cdata;
$worker_exited = ($raw_status & 0x7f) === 0;
$worker_code = ($raw_status >> 8) & 0xff;
if (!$worker_exited || $worker_code !== 0) {
    echo "worker failed", ($worker_note !== "" ? ": $worker_note" : ""), "\n";
    $ok = false;
    $id_worker = 0;
} else {
    $id_worker = (int) $worker_note;
    if (!check_id($id_worker, "worker")) {
        $ok = false;
    }
}

$held = [$scope->new("int32_t")];
$local = FFI::addr($held[0]);
$id_local = zend_test_ffi_guard_id($local);
if (!check_id($id_local, "local")) {
    $ok = false;
}
foreach ([$id_ab, $id_ba, $id_load, $id_shm, $id_worker] as $existing) {
    if ($existing !== 0 && $id_local === $existing) {
        echo "request-local id collided with an id stored in SHM\n";
        $ok = false;
        break;
    }
}

if (zend_test_ffi_guard_id($ab) !== $id_ab || zend_test_ffi_guard_id($ba) !== $id_ba) {
    echo "ffi.preload id changed after the worker\n";
    $ok = false;
}
if (zend_test_ffi_guard_id($loaded) !== $id_load) {
    echo "opcache.preload id changed after the worker\n";
    $ok = false;
}
if (zend_test_ffi_guard_id(FFI::cdef($shm_code)->new("shm_ab")) !== $id_shm) {
    echo "shm id changed after the worker\n";
    $ok = false;
}

var_dump(field_sum($ab, $ba));

$worker = FFI::cdef("typedef struct { int32_t b; int32_t a; } jit_worker_ba;");
$w = $worker->new("jit_worker_ba");
$w->b = 30;
$w->a = 3;
var_dump(field_sum($w, $ba));

$freed = [];
for ($i = 0; $i < 32; $i++) {
    $cell = $scope->new("int32_t");
    $freed[] = FFI::addr($cell);
}
$freed_ids = [];
foreach ($freed as $ptr) {
    $freed_ids[zend_test_ffi_guard_id($ptr)] = true;
}
$freed = [];
for ($i = 0; $i < 32; $i++) {
    $cell = $scope->new("int32_t");
    $ptr = FFI::addr($cell);
    $id = zend_test_ffi_guard_id($ptr);
    if (isset($freed_ids[$id]) || $id === $id_ab || $id === $id_ba || $id === $id_load || $id === $id_shm || ($id_worker >= 0x10000 && $id === $id_worker)) {
        echo "guard id $id was reused after the type was freed\n";
        $ok = false;
        break;
    }
}

if (zend_test_ffi_guard_id($ab) !== $id_ab || zend_test_ffi_guard_id($shm_val) !== $id_shm) {
    echo "stable id changed after request memory was reused\n";
    $ok = false;
}

echo $ok ? "ok\n" : "failed\n";
?>
--EXPECT--
int(25)
int(25)
int(30)
ok
