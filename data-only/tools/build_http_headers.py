"""Adapt only header reads in the pinned SDK, in project build output.

No global package edits or vendored SDK copy. Fail closed if SDK input changes.
The original LGPL notice and all multipart/raw parsing remain unchanged.
"""
import hashlib
from pathlib import Path

SDK_SHA256 = '122de5397729899ac8600d545f7ed4b8a02298351a4f1b0fa5c7fa73f87a14d0'


def transform(raw, helper):
    if hashlib.sha256(raw).hexdigest() != SDK_SHA256:
        raise RuntimeError('WebServer Parsing.cpp changed; review cooperative header adaptation before building')
    source = raw.decode('utf8')
    initial = "  String req = client.readStringUntil('\\r');\n  client.readStringUntil('\\n');"
    repeated = "      req = client.readStringUntil('\\r');\n      client.readStringUntil('\\n');"
    if source.count(initial) != 1 or source.count(repeated) != 2:
        raise RuntimeError('Unexpected SDK request-header layout')
    source = source.replace(initial, '  CooperativeHeader::Reader<WiFiClient> headers(client,cooperativeHeaderProgress);\n  String req;\n  if(!headers.line(req))return false;')
    source = source.replace(repeated, '      if(!headers.line(req))return false;')
    return '#include "' + helper + '"\nextern void cooperativeHeaderProgress();\n' + source


def register(env):
    def middleware(build_env, node):
        original = Path(node.srcnode().get_abspath())
        if original.name != 'Parsing.cpp' or original.parent.name != 'src' or original.parent.parent.name != 'WebServer':
            return node
        root = Path(env.subst('$PROJECT_DIR'))
        target = Path(env.subst('$BUILD_DIR')) / 'cooperative-framework/Parsing.cpp'
        target.parent.mkdir(parents=True, exist_ok=True)
        content = transform(original.read_bytes(), (root / 'src/cooperative_header.h').as_posix())
        if not target.exists() or target.read_text(encoding='utf8') != content:
            target.write_text(content, encoding='utf8', newline='\n')
        return build_env.Object(target=str(target.with_suffix('.o')), source=str(target))[0]
    env.AddBuildMiddleware(middleware, '*Parsing.cpp')


if 'Import' in globals():
    Import('env')
    register(env)
