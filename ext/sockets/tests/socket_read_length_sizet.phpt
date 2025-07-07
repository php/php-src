--TEST--
socket_read(), socket_recv() and socket_recvfrom() $length overflow on narrow size_t
--EXTENSIONS--
sockets
--SKIPIF--
<?php
if (PHP_SYS_SIZE >= PHP_INT_SIZE) {
    die("skip size_t is not narrower than zend_long on this platform");
}
if (PHP_OS_FAMILY === 'Windows') {
    die('skip socket_create_pair() does not support AF_UNIX on Windows');
}
?>
--FILE--
<?php
/* All three functions allocate a string of $length bytes (plus one for
 * socket_recvfrom()) and receive into it. The overflow checks only excluded
 * ZEND_LONG_MAX, assuming zend_long is as wide as size_t. Above
 * PHP_STRING_MAX_LENGTH the allocation size wrapped around in
 * zend_string_alloc(), so the buffer got far too small and was then overrun
 * by the received data. Beyond SIZE_MAX the length was silently truncated, so
 * for example SIZE_MAX + 6 received only 5 bytes. */
if (!socket_create_pair(AF_UNIX, SOCK_STREAM, 0, $pair)) {
    die("socket_create_pair() failed");
}
[$reader, $writer] = $pair;
socket_set_nonblock($reader);
socket_write($writer, "hello world");

$sizeMax = 2 ** (PHP_SYS_SIZE * 8) - 1;

$lengths = [
    'STR_MAX'    => PHP_STRING_MAX_LENGTH,
    'STR_MAX+1'  => PHP_STRING_MAX_LENGTH + 1,
    'SIZE_MAX'   => $sizeMax,
    'SIZE_MAX+1' => $sizeMax + 1,
    'SIZE_MAX+6' => $sizeMax + 6,
    'INT_MAX'    => PHP_INT_MAX,
];

foreach ($lengths as $label => $length) {
    /* socket_read() and socket_recv() accept PHP_STRING_MAX_LENGTH itself,
     * which would only fail on the memory limit. */
    if ($label !== 'STR_MAX') {
        echo "$label socket_read: ";
        var_dump(socket_read($reader, $length));

        echo "$label socket_recv: ";
        var_dump(socket_recv($reader, $buf, $length, 0));
    }

    /* socket_recvfrom() allocates one byte more. */
    echo "$label socket_recvfrom: ";
    var_dump(socket_recvfrom($reader, $buf, $length, 0, $addr));
}

/* Nothing was received by the rejected calls. */
var_dump(socket_read($reader, 100));
?>
--EXPECT--
STR_MAX socket_recvfrom: bool(false)
STR_MAX+1 socket_read: bool(false)
STR_MAX+1 socket_recv: bool(false)
STR_MAX+1 socket_recvfrom: bool(false)
SIZE_MAX socket_read: bool(false)
SIZE_MAX socket_recv: bool(false)
SIZE_MAX socket_recvfrom: bool(false)
SIZE_MAX+1 socket_read: bool(false)
SIZE_MAX+1 socket_recv: bool(false)
SIZE_MAX+1 socket_recvfrom: bool(false)
SIZE_MAX+6 socket_read: bool(false)
SIZE_MAX+6 socket_recv: bool(false)
SIZE_MAX+6 socket_recvfrom: bool(false)
INT_MAX socket_read: bool(false)
INT_MAX socket_recv: bool(false)
INT_MAX socket_recvfrom: bool(false)
string(11) "hello world"
