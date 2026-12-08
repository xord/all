%w[../xot ../rucy ../rays ../reflex .]
  .map  {|s| File.expand_path "../#{s}/lib", __dir__}
  .each {|s| $:.unshift s if !$:.include?(s) && File.directory?(s)}

require 'xot/test'
require 'reflex'
require 'reflex-terminal'

require 'pathname'
require 'tmpdir'
require 'test/unit'

include Xot::Test
