# -*- mode: ruby -*-

%w[../xot ../rucy ../rays .]
  .map  {|s| File.expand_path "#{s}/lib", __dir__}
  .each {|s| $:.unshift s if !$:.include?(s) && File.directory?(s)}

require 'rucy/rake'

require 'xot/extension'
require 'rucy/extension'
require 'rays/extension'
require 'reflex/extension'


EXTENSIONS  = [Xot, Rucy, Rays, Reflex]
GEMNAME     = 'reflexion'
TESTS_ALONE = ['test/test_reflex_init.rb']

install_packages apt: %w[libsdl2-dev]

use_external_library 'https://github.com/erincatto/box2d',
  tag:     'v3.1.1',
  incdirs: %w[include src],
  srcdirs: 'src',
  defs:    ['B2_MAX_WORLDS=256', *('BOX2D_DISABLE_SIMD' if wasm?)]

use_external_library 'https://github.com/thestk/rtmidi',
  tag:         '6.0.0',
  incdirs:     'rtmidi',
  srcdirs:     'rtmidi',
  defs:        -> {
    case
    when osx?   then '__MACOSX_CORE__'
    when win32? then '__WINDOWS_MM__'
    when linux? then '__LINUX_ALSA__'
    end
  }.call,
  after_clone: -> {
    sh %( mkdir rtmidi && cp RtMidi.* rtmidi )

    # the event loop of the app already takes in the port changes, and running
    # it from inside RtMidi calls the timers and events of the app too early
    spin = /^[ \t]*CFRunLoopRunInMode\([^)]*\);\n/
    filter_file 'rtmidi/RtMidi.cpp' do |src|
      count = src.scan(spin).size
      raise "expected 6 run loop calls in RtMidi.cpp, found #{count}" if count != 6
      src.gsub spin, ''
    end
  }

default_tasks :ext
use_bundler
build_native_library
build_ruby_extension
test_ruby_extension
generate_documents
build_ruby_gem
