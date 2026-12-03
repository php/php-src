--TEST--
mime_content_type() prevents closing the stream while it is in use
--EXTENSIONS--
fileinfo
--FILE--
<?php

class NonSeekableStream {
    public $context;
    private bool $done = false;
    public function stream_open($path, $mode, $options, &$opened_path) { return true; }
    public function stream_read($count) {
        if ($this->done) {
            return '';
        }
        $this->done = true;
        return "hello world\n";
    }
    public function stream_eof() { return $this->done; }
}

stream_wrapper_register('nonseek', NonSeekableStream::class);
$fp = fopen('nonseek://test', 'r');

$closed_in_handler = null;
set_error_handler(function (int $errno, string $errstr) use (&$fp, &$closed_in_handler): bool {
    if ($closed_in_handler === null) {
        $closed_in_handler = false;
        $closed_in_handler = @fclose($fp);
    }
    return true;
});

var_dump(mime_content_type($fp));
restore_error_handler();
var_dump($closed_in_handler);
var_dump(fclose($fp));
?>
--EXPECT--
string(10) "text/plain"
bool(false)
bool(true)
