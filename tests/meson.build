foreach nome : ['guarda', 'uri', 'argumentos', 'trecho', 'trabalho', 'ligacoes']
  test(nome, executable('test-' + nome, 'test-' + nome + '.c', dependencies: nucleo_dep), protocol: 'tap')
endforeach
test('gravar', executable('test-gravar', 'test-gravar.c', '../norvald/nv-gravar.c', include_directories: [include_directories('../norvald'), cabecalhos], dependencies: [document_dep, gio_dep]), protocol: 'tap')
test('lugares', executable('test-lugares', 'test-lugares.c', '../norvald/nv-lugares.c', '../norvald/nv-traco.c',
  include_directories: include_directories('../norvald'), dependencies: [gio_dep, gio_unix_dep, json_dep, dependency('cairo')]), protocol: 'tap')
