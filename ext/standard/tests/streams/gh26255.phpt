--TEST--
GH-26255 (stream_select() continues after a TypeError for an invalid stream)
--FILE--
<?php
function test(?array $r, ?array $w, ?array $e) {
    try {
        var_dump(stream_select($r, $w, $e, 0, 0));
    } catch (Throwable $t) {
        for ($cur = $t; $cur !== null; $cur = $cur->getPrevious()) {
            echo $cur::class, ': ', $cur->getMessage(), "\n";
        }
    }
}

$domain = PHP_OS_FAMILY === 'Windows' ? STREAM_PF_INET : STREAM_PF_UNIX;
[$open1, $open2] = stream_socket_pair($domain, STREAM_SOCK_STREAM, 0);
[$closed1, $closed2] = stream_socket_pair($domain, STREAM_SOCK_STREAM, 0);
fclose($closed1);

echo "Only a closed stream:\n";
test([$closed1], null, null);

echo "Open and closed stream:\n";
test([$open1, $closed1], null, null);

echo "Closed stream in write set:\n";
test([$open1], [$closed1], null);

echo "Not a resource:\n";
test([$open1, 42], null, null);
?>
--EXPECT--
Only a closed stream:
TypeError: stream_select(): supplied resource is not a valid stream resource
Open and closed stream:
TypeError: stream_select(): supplied resource is not a valid stream resource
Closed stream in write set:
TypeError: stream_select(): supplied resource is not a valid stream resource
Not a resource:
TypeError: stream_select(): supplied argument is not a valid stream resource
