--TEST--
mail() on Windows: a dot at the very start of the message body must be stuffed
--SKIPIF--
<?php
if (substr(PHP_OS, 0, 3) !== 'WIN') {
    die('skip windows only test');
}
if (!function_exists('proc_open')) {
    die('skip proc_open() is required');
}
?>
--INI--
SMTP=127.0.0.1
sendmail_from=from@example.com
--FILE--
<?php

/* Minimal one-shot SMTP server on the loopback interface. For every
 * connection it records the verbs of the commands it received and the lines
 * of the message body (everything after the header block), then prints them as
 * JSON once all connections were handled. */
$server_code = <<<'CODE'
$server = stream_socket_server('tcp://127.0.0.1:0', $errno, $errstr);
if (!$server) {
    fwrite(STDERR, "listen failed: $errstr\n");
    exit(1);
}
fwrite(STDOUT, (int) substr(strrchr(stream_socket_get_name($server, false), ':'), 1) . "\n");
fflush(STDOUT);

$results = [];
for ($i = 0; $i < 2; $i++) {
    $conn = @stream_socket_accept($server, 30);
    if (!$conn) {
        break;
    }
    stream_set_timeout($conn, 30);
    fwrite($conn, "220 test ESMTP\r\n");
    $verbs = [];
    $body = [];
    $in_data = false;
    $in_body = false;
    while (($line = fgets($conn)) !== false) {
        if ($in_data) {
            if ($line === ".\r\n") {
                $in_data = false;
                fwrite($conn, "250 queued\r\n");
            } elseif ($in_body) {
                $body[] = rtrim($line, "\r\n");
            } elseif ($line === "\r\n") {
                $in_body = true;
            }
            continue;
        }
        $verb = strtoupper(strtok(rtrim($line, "\r\n"), ' '));
        $verbs[] = $verb;
        if ($verb === 'DATA') {
            $in_data = true;
            fwrite($conn, "354 go ahead\r\n");
        } elseif ($verb === 'QUIT') {
            fwrite($conn, "221 bye\r\n");
            break;
        } else {
            fwrite($conn, "250 ok\r\n");
        }
    }
    fclose($conn);
    $results[] = ['commands' => $verbs, 'body' => $body];
}
echo json_encode($results), "\n";
CODE;

$proc = proc_open(
    [PHP_BINARY, '-n', '-d', 'display_errors=0', '-r', $server_code],
    [1 => ['pipe', 'w'], 2 => ['pipe', 'w']],
    $pipes
);
$port = (int) fgets($pipes[1]);
if (!$port) {
    die('Failed to start the test SMTP server: ' . stream_get_contents($pipes[2]));
}
ini_set('smtp_port', (string) $port);

/* The first line of the body is not preceded by "\n", but it has to be
 * dot-stuffed all the same; otherwise ".\r\n" would end the DATA section. */
$messages = [
    ".\r\nMAIL FROM:<attacker@example.com>",
    ".hidden\r\nline\r\n.second",
];
foreach ($messages as $message) {
    var_dump(mail('to@example.com', 'subject', $message));
}

foreach (json_decode(stream_get_contents($pipes[1]), true) as $i => $result) {
    echo "Message $i\n";
    echo "Commands: ", implode(' ', $result['commands']), "\n";
    echo "Body: ", json_encode($result['body']), "\n";
}

fclose($pipes[1]);
fclose($pipes[2]);
proc_close($proc);
?>
--EXPECT--
bool(true)
bool(true)
Message 0
Commands: HELO MAIL RCPT DATA QUIT
Body: ["..","MAIL FROM:<attacker@example.com>"]
Message 1
Commands: HELO MAIL RCPT DATA QUIT
Body: ["..hidden","line","..second"]
