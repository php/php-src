--TEST--
Chunks with out of bounds sizes are ignored
--EXTENSIONS--
sysvshm
shmop
--FILE--
<?php
$pack = PHP_INT_SIZE === 8 ? 'q' : 'l';
$chunk = 8 + 4 * PHP_INT_SIZE;

echo "next out of bounds:\n";
$key = ftok(__DIR__ . '/shm_corrupted_chunk.phpt', 't');
$s = shm_attach($key, 1024);
shm_put_var($s, 1, 'a');
shmop_write(shmop_open($key, 'w', 0, 0), pack($pack, 0x10000), $chunk + 2 * PHP_INT_SIZE);
var_dump(shm_has_var($s, 1));
var_dump(shm_remove_var($s, 1));
var_dump(shm_put_var($s, 2, 'b'));
shm_remove($s);

echo "length out of bounds:\n";
$key = ftok(__DIR__ . '/shm_corrupted_chunk.phpt', 'u');
$s = shm_attach($key, 1024);
shm_put_var($s, 1, 'a');
shmop_write(shmop_open($key, 'w', 0, 0), pack($pack, 0x10000), $chunk + PHP_INT_SIZE);
var_dump(shm_has_var($s, 1));
var_dump(shm_put_var($s, 2, 'b'));
var_dump(shm_get_var($s, 2));
shm_remove($s);

echo "replace before a chunk with next out of bounds:\n";
$key = ftok(__DIR__ . '/shm_corrupted_chunk.phpt', 'v');
$s = shm_attach($key, 1024);
shm_put_var($s, 1, 'a');
shm_put_var($s, 2, 'b');
$first = intdiv(8 + 4 * PHP_INT_SIZE - 1, PHP_INT_SIZE) * PHP_INT_SIZE + PHP_INT_SIZE;
shmop_write(shmop_open($key, 'w', 0, 0), pack($pack, 0x10000), $chunk + $first + 2 * PHP_INT_SIZE);
var_dump(shm_put_var($s, 1, 'c'));
var_dump(shm_get_var($s, 1));
shm_remove($s);
?>
--EXPECTF--
next out of bounds:
bool(false)

Warning: shm_remove_var(): Variable key 1 doesn't exist in %s on line %d
bool(false)

Warning: shm_put_var(): Variable data in shared memory is corrupted in %s on line %d
bool(false)
length out of bounds:
bool(false)
bool(true)
string(1) "b"
replace before a chunk with next out of bounds:

Warning: shm_put_var(): Variable data in shared memory is corrupted in %s on line %d
bool(false)
string(1) "a"
--CLEAN--
<?php
foreach (['t', 'u', 'v'] as $proj) {
    $raw = @shmop_open(ftok(__DIR__ . '/shm_corrupted_chunk.phpt', $proj), 'w', 0, 0);
    if ($raw) {
        shmop_delete($raw);
    }
}
?>
