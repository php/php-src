--TEST--
Stream closed by __toString() during ZPP must not cause use-after-free
--FILE--
<?php

class CloseStream {
    public function __construct(private $stream, private string $value = 'x') {}

    public function __toString(): string {
        fclose($this->stream);
        return $this->value;
    }
}

$cases = [
    'fwrite' => fn($s) => fwrite($s, new CloseStream($s, 'x')),
    'fwrite empty' => fn($s) => fwrite($s, new CloseStream($s, '')),
    'fwrite named' => fn($s) => fwrite(data: new CloseStream($s, 'x'), stream: $s),
    'fwrite call_user_func_array ref' => function ($s) {
        $args = [&$s, new CloseStream($s, 'x')];
        return call_user_func_array('fwrite', $args);
    },
    'fputs' => fn($s) => fputs($s, new CloseStream($s, 'x')),
    'fputcsv delimiter' => fn($s) => fputcsv($s, ['a'], new CloseStream($s, ',')),
    'fputcsv enclosure' => fn($s) => fputcsv($s, ['a'], ',', new CloseStream($s, '"')),
    'fputcsv escape' => fn($s) => fputcsv($s, ['a'], ',', '"', new CloseStream($s, '')),
    'fputcsv eol' => fn($s) => fputcsv($s, ['a'], ',', '"', '', new CloseStream($s, "\n")),
    'fgetcsv delimiter' => fn($s) => fgetcsv($s, 0, new CloseStream($s, ',')),
    'fgetcsv enclosure' => fn($s) => fgetcsv($s, 0, ',', new CloseStream($s, '"')),
    'fgetcsv escape' => fn($s) => fgetcsv($s, 0, ',', '"', new CloseStream($s, '')),
    'fprintf format' => fn($s) => fprintf($s, new CloseStream($s, 'x')),
    'vfprintf format' => fn($s) => vfprintf($s, new CloseStream($s, 'x'), []),
    'stream_get_line' => fn($s) => stream_get_line($s, 10, new CloseStream($s, "\n")),
    'stream_filter_append' => fn($s) => stream_filter_append($s, new CloseStream($s, 'string.rot13')),
    'stream_filter_prepend' => fn($s) => stream_filter_prepend($s, new CloseStream($s, 'string.rot13')),
    'stream_bucket_new' => fn($s) => stream_bucket_new($s, new CloseStream($s, 'x')),
    'stream_socket_sendto data' => fn($s) => stream_socket_sendto($s, new CloseStream($s, 'x')),
    'stream_socket_sendto addr' => fn($s) => stream_socket_sendto($s, 'x', 0, new CloseStream($s, '127.0.0.1:1')),
];

foreach ($cases as $name => $fn) {
    $s = fopen('php://memory', 'w+');
    try {
        $fn($s);
        echo "$name: NO ERROR\n";
    } catch (TypeError $e) {
        echo "$name: ", $e->getMessage(), "\n";
    }
}
?>
--EXPECT--
fwrite: fwrite(): Argument #1 ($stream) must be an open stream resource
fwrite empty: fwrite(): Argument #1 ($stream) must be an open stream resource
fwrite named: fwrite(): Argument #1 ($stream) must be an open stream resource
fwrite call_user_func_array ref: fwrite(): Argument #1 ($stream) must be an open stream resource
fputs: fputs(): Argument #1 ($stream) must be an open stream resource
fputcsv delimiter: fputcsv(): Argument #1 ($stream) must be an open stream resource
fputcsv enclosure: fputcsv(): Argument #1 ($stream) must be an open stream resource
fputcsv escape: fputcsv(): Argument #1 ($stream) must be an open stream resource
fputcsv eol: fputcsv(): Argument #1 ($stream) must be an open stream resource
fgetcsv delimiter: fgetcsv(): Argument #1 ($stream) must be an open stream resource
fgetcsv enclosure: fgetcsv(): Argument #1 ($stream) must be an open stream resource
fgetcsv escape: fgetcsv(): Argument #1 ($stream) must be an open stream resource
fprintf format: fprintf(): Argument #1 ($stream) must be an open stream resource
vfprintf format: vfprintf(): Argument #1 ($stream) must be an open stream resource
stream_get_line: stream_get_line(): Argument #1 ($stream) must be an open stream resource
stream_filter_append: stream_filter_append(): Argument #1 ($stream) must be an open stream resource
stream_filter_prepend: stream_filter_prepend(): Argument #1 ($stream) must be an open stream resource
stream_bucket_new: stream_bucket_new(): Argument #1 ($stream) must be an open stream resource
stream_socket_sendto data: stream_socket_sendto(): Argument #1 ($socket) must be an open stream resource
stream_socket_sendto addr: stream_socket_sendto(): Argument #1 ($socket) must be an open stream resource
