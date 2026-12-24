# Norvald Leitor, 21/12/2026. A janela do Evince 48.1 ligada na libevview3/libevdocument3 do Debian.
project('norvald-leitor', 'c',
  version: '48.1.1',
  license: 'GPL-2.0-or-later',
  meson_version: '>= 1.0',
  default_options: ['buildtype=release', 'prefix=/usr', 'c_std=gnu11'])

gnome = import('gnome')
cc = meson.get_compiler('c')

app_id = 'org.norvald.Leitor'

glib_dep = dependency('glib-2.0', version: '>= 2.74')
gio_dep = dependency('gio-2.0')
gio_unix_dep = dependency('gio-unix-2.0')
json_dep = dependency('json-glib-1.0')

add_project_arguments('-DHAVE_CONFIG_H', '-DEVINCE_COMPILATION', '-Wno-deprecated-declarations', language: 'c')

# a lógica nossa que não depende de janela: é o que os testes cobrem
nucleo = static_library('nucleo',
  'norvald/nv-argumentos.c', 'norvald/nv-guarda.c', 'norvald/nv-ligacoes.c', 'norvald/nv-trabalho.c', 'norvald/nv-trecho.c',
  'norvald/nv-uri.c',
  dependencies: [glib_dep, gio_dep, json_dep])
nucleo_dep = declare_dependency(link_with: nucleo, include_directories: 'norvald', dependencies: [glib_dep, gio_dep])

gtk_dep = dependency('gtk+-3.0', version: '>= 3.24')
view_dep = dependency('evince-view-3.0', version: '>= 48')
document_dep = dependency('evince-document-3.0', version: '>= 48')

conf = configuration_data()
conf.set10('_GNU_SOURCE', true)
conf.set_quoted('APPLICATION_ID', app_id)
conf.set_quoted('PACKAGE_ICON_NAME', 'norvald-leitor')
conf.set_quoted('PACKAGE_VERSION', meson.project_version())
conf.set_quoted('VERSION', meson.project_version())
# textos herdados e não alterados continuam traduzidos pelo evince-common
conf.set_quoted('GETTEXT_PACKAGE', 'evince')
conf.set('ENABLE_NLS', true)
conf.set('WITH_KEYRING', true)
conf.set10('GTKUNIXPRINT_ENABLED', true)
conf.set('HAVE_HIDPI_SUPPORT', true)
conf.set('HAVE__NL_MEASUREMENT_MEASUREMENT', true)
configure_file(output: 'config.h', configuration: conf)

# os fontes herdados incluem pelos nomes internos ("ev-view.h")
evince_inc = view_dep.get_variable(pkgconfig: 'includedir') / 'evince' / '3.0'
cabecalhos = include_directories(evince_inc / 'libview', evince_inc / 'libdocument', is_system: true)

recursos = gnome.compile_resources('leitor-resources', 'data/leitor.gresource.xml',
  source_dir: ['shell', 'norvald', 'data'], c_name: 'ev')

fontes = files(
  'cut-n-paste/gimpcellrenderertoggle/gimpcellrenderertoggle.c',
  'libmisc/ev-page-action-widget.c',
  'libmisc/ev-search-box.c',
  'properties/ev-properties-view.c',
  'shell/ev-annotation-properties-dialog.c',
  'shell/ev-annotations-toolbar.c',
  'shell/ev-application.c',
  'shell/ev-bookmarks.c',
  'shell/ev-file-monitor.c',
  'shell/ev-find-sidebar.c',
  'shell/ev-history.c',
  'shell/ev-keyring.c',
  'shell/ev-loading-message.c',
  'shell/ev-message-area.c',
  'shell/ev-metadata.c',
  'shell/ev-password-view.c',
  'shell/ev-progress-message-area.c',
  'shell/ev-properties-dialog.c',
  'shell/ev-properties-fonts.c',
  'shell/ev-properties-license.c',
  'shell/ev-sidebar-annotations.c',
  'shell/ev-sidebar-attachments.c',
  'shell/ev-sidebar-bookmarks.c',
  'shell/ev-sidebar-layers.c',
  'shell/ev-sidebar-links.c',
  'shell/ev-sidebar-page.c',
  'shell/ev-sidebar-thumbnails.c',
  'shell/ev-utils.c',
  'shell/ev-window-title.c',
  'shell/ev-window.c',
  'shell/ev-zoom-action.c',
  'shell/main.c',
  'norvald/nv-barra.c',
  'norvald/nv-barrinha.c',
  'norvald/nv-citacao.c',
  'norvald/nv-gravar.c',
  'norvald/nv-inicio.c',
  'norvald/nv-lateral.c',
  'norvald/nv-lugares.c',
  'norvald/nv-motor.c',
  'norvald/nv-traco.c',
)

executable('norvald-leitor',
  fontes, recursos,
  include_directories: [include_directories('.', 'shell', 'libmisc', 'properties', 'norvald',
    'cut-n-paste/gimpcellrenderertoggle'), cabecalhos],
  dependencies: [nucleo_dep, json_dep, gtk_dep, view_dep, document_dep, gio_unix_dep,
    dependency('gtk+-unix-print-3.0'), dependency('libhandy-1', version: '>= 1.5'),
    dependency('libsecret-1'), cc.find_library('m')],
  install: true)

install_data('data/norvald-leitor.desktop', install_dir: get_option('datadir') / 'applications')
install_data('data/norvald-leitor.svg', install_dir: get_option('datadir') / 'icons/hicolor/scalable/apps')
install_data('data/org.norvald.Leitor.gschema.xml', install_dir: get_option('datadir') / 'glib-2.0/schemas')
install_data('dist/apparmor/usr.bin.norvald-leitor', install_dir: get_option('datadir') / 'norvald-leitor/apparmor')
install_data('dist/apparmor/abstractions/norvald-leitor',
  install_dir: get_option('datadir') / 'norvald-leitor/apparmor/abstractions')
# para rodar sem instalar (testes, telas): GSETTINGS_SCHEMA_DIR=<build>/data
subdir('data')
gnome.post_install(glib_compile_schemas: true, gtk_update_icon_cache: true, update_desktop_database: true)

subdir('tests')
