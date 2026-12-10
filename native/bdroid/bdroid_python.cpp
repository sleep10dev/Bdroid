/* SPDX-License-Identifier: GPL-3.0-or-later */
/** \file
 * \ingroup bdroid
 *
 * Interpretador Python embutido e o módulo `bdroid`.
 *
 * O módulo é a única porta do script para a malha: cada função é um invólucro
 * fino sobre `bdroid_api.hh`, então o script edita a mesma BMesh que o HUD
 * desenha. `stdout`/`stderr` são redirecionados para um buffer consultado pelo
 * app (`bdroid_python_output`), para o script não escrever no nada.
 */

#include "bdroid_python.hh"

#include <cstdio>
#include <cstring>
#include <string>

#if BDROID_WITH_PYTHON

#  define PY_SSIZE_T_CLEAN
#  include <Python.h>

#  include "bdroid_api.hh"

namespace {

BdroidMesh *g_mesh = nullptr;
bool g_ready = false;
std::string g_output;

void set_error(char *r_err, int err_len, const char *message)
{
  if (r_err == nullptr || err_len <= 0) {
    return;
  }
  std::snprintf(r_err, (size_t)err_len, "%s", message != nullptr ? message : "");
}

/** Última linha não vazia do buffer de saída (a mensagem do Python). */
void copy_last_line(char *r_err, int err_len)
{
  if (r_err == nullptr || err_len <= 0) {
    return;
  }
  r_err[0] = '\0';

  size_t end = g_output.size();
  while (end > 0 && (g_output[end - 1] == '\n' || g_output[end - 1] == '\r')) {
    --end;
  }
  size_t begin = g_output.rfind('\n', end == 0 ? 0 : end - 1);
  begin = (begin == std::string::npos) ? 0 : begin + 1;

  std::string line = (end > begin) ? g_output.substr(begin, end - begin) : std::string();
  if (line.empty()) {
    std::snprintf(r_err, (size_t)err_len, "erro no script");
    return;
  }
  std::snprintf(r_err, (size_t)err_len, "%s", line.c_str());
}

#define BDROID_NEED_MESH()                                                                    \
  do {                                                                                        \
    if (g_mesh == nullptr) {                                                                  \
      PyErr_SetString(PyExc_RuntimeError, "nenhuma malha ativa");                             \
      return nullptr;                                                                         \
    }                                                                                         \
  } while (0)

/** Traduz "x"/"y"/"z" (ou 0/1/2) no índice do eixo. */
bool parse_axis(PyObject *obj, int *r_axis)
{
  if (obj == nullptr || obj == Py_None) {
    *r_axis = 2;
    return true;
  }
  if (PyLong_Check(obj)) {
    const long value = PyLong_AsLong(obj);
    if (value < 0 || value > 2) {
      PyErr_SetString(PyExc_ValueError, "eixo deve ser X, Y, Z ou 0..2");
      return false;
    }
    *r_axis = (int)value;
    return true;
  }
  if (PyUnicode_Check(obj)) {
    const char *text = PyUnicode_AsUTF8(obj);
    if (text == nullptr) {
      return false;
    }
    if (text[0] == 'x' || text[0] == 'X') {
      *r_axis = 0;
      return true;
    }
    if (text[0] == 'y' || text[0] == 'Y') {
      *r_axis = 1;
      return true;
    }
    if (text[0] == 'z' || text[0] == 'Z') {
      *r_axis = 2;
      return true;
    }
  }
  PyErr_SetString(PyExc_ValueError, "eixo deve ser X, Y, Z ou 0..2");
  return false;
}

/** 1/0 do C vira True e a falha vira exceção com o nome da função. */
PyObject *result_or_raise(int ok, const char *what)
{
  if (!ok) {
    PyErr_Format(PyExc_RuntimeError, "%s falhou (sem seleção ou geometria inválida)", what);
    return nullptr;
  }
  return Py_NewRef(Py_True);
}

/* ------------------------------ saída ------------------------------ */

PyObject *py_capture(PyObject *, PyObject *args)
{
  const char *text = nullptr;
  if (!PyArg_ParseTuple(args, "s", &text)) {
    return nullptr;
  }
  if (text != nullptr) {
    g_output += text;
  }
  return Py_NewRef(Py_None);
}

/* ---------------------------- malha -------------------------------- */

PyObject *py_clear(PyObject *, PyObject *)
{
  BDROID_NEED_MESH();
  bdroid_mesh_clear(g_mesh);
  return Py_NewRef(Py_None);
}

PyObject *py_cube(PyObject *, PyObject *args)
{
  BDROID_NEED_MESH();
  double size = 2.0;
  if (!PyArg_ParseTuple(args, "|d", &size)) {
    return nullptr;
  }
  return result_or_raise(bdroid_mesh_primitive_cube(g_mesh, (float)size), "cube");
}

PyObject *py_sphere(PyObject *, PyObject *args)
{
  BDROID_NEED_MESH();
  double radius = 1.2;
  int u = 24, v = 12;
  if (!PyArg_ParseTuple(args, "|dii", &radius, &u, &v)) {
    return nullptr;
  }
  return result_or_raise(
      bdroid_mesh_primitive_uvsphere(g_mesh, u, v, (float)radius), "sphere");
}

PyObject *py_ico_sphere(PyObject *, PyObject *args)
{
  BDROID_NEED_MESH();
  double radius = 1.2;
  int subdivisions = 2;
  if (!PyArg_ParseTuple(args, "|di", &radius, &subdivisions)) {
    return nullptr;
  }
  return result_or_raise(
      bdroid_mesh_primitive_icosphere(g_mesh, subdivisions, (float)radius), "ico_sphere");
}

PyObject *py_cone(PyObject *, PyObject *args)
{
  BDROID_NEED_MESH();
  double r1 = 1.2, r2 = 0.0, depth = 2.0;
  int segments = 24;
  if (!PyArg_ParseTuple(args, "|dddi", &r1, &r2, &depth, &segments)) {
    return nullptr;
  }
  return result_or_raise(
      bdroid_mesh_primitive_cone(g_mesh, segments, (float)r1, (float)r2, (float)depth), "cone");
}

PyObject *py_circle(PyObject *, PyObject *args)
{
  BDROID_NEED_MESH();
  double radius = 1.2;
  int segments = 24, cap = 1;
  if (!PyArg_ParseTuple(args, "|dii", &radius, &segments, &cap)) {
    return nullptr;
  }
  return result_or_raise(
      bdroid_mesh_primitive_circle(g_mesh, segments, (float)radius, cap), "circle");
}

PyObject *py_grid(PyObject *, PyObject *args)
{
  BDROID_NEED_MESH();
  int x = 4, y = 4;
  double size = 2.0;
  if (!PyArg_ParseTuple(args, "|iid", &x, &y, &size)) {
    return nullptr;
  }
  return result_or_raise(bdroid_mesh_primitive_grid(g_mesh, x, y, (float)size), "grid");
}

PyObject *py_monkey(PyObject *, PyObject *args)
{
  BDROID_NEED_MESH();
  double size = 2.0;
  if (!PyArg_ParseTuple(args, "|d", &size)) {
    return nullptr;
  }
  return result_or_raise(bdroid_mesh_primitive_monkey(g_mesh, (float)size), "monkey");
}

PyObject *py_counts(PyObject *, PyObject *)
{
  BDROID_NEED_MESH();
  int verts = 0, edges = 0, faces = 0;
  bdroid_mesh_counts(g_mesh, &verts, &edges, &faces);
  return Py_BuildValue("{s:i,s:i,s:i,s:i}",
                       "verts",
                       verts,
                       "edges",
                       edges,
                       "faces",
                       faces,
                       "selected",
                       bdroid_mesh_selected_count(g_mesh));
}

PyObject *py_bounds(PyObject *, PyObject *)
{
  BDROID_NEED_MESH();
  float bb_min[3] = {0.0f, 0.0f, 0.0f};
  float bb_max[3] = {0.0f, 0.0f, 0.0f};
  if (!bdroid_mesh_bounds(g_mesh, bb_min, bb_max)) {
    return Py_NewRef(Py_None);
  }
  return Py_BuildValue("((fff),(fff))",
                       (double)bb_min[0],
                       (double)bb_min[1],
                       (double)bb_min[2],
                       (double)bb_max[0],
                       (double)bb_max[1],
                       (double)bb_max[2]);
}

/* --------------------------- seleção ------------------------------- */

PyObject *py_select_all(PyObject *, PyObject *args)
{
  BDROID_NEED_MESH();
  int on = 1;
  if (!PyArg_ParseTuple(args, "|p", &on)) {
    return nullptr;
  }
  bdroid_mesh_select_all(g_mesh, on);
  return Py_NewRef(Py_None);
}

PyObject *py_select(PyObject *, PyObject *args)
{
  BDROID_NEED_MESH();
  int face = 0, on = 1;
  if (!PyArg_ParseTuple(args, "i|p", &face, &on)) {
    return nullptr;
  }
  if (!bdroid_mesh_face_select(g_mesh, face, on)) {
    PyErr_Format(PyExc_IndexError, "face %d inexistente", face);
    return nullptr;
  }
  return Py_NewRef(Py_None);
}

/* --------------------------- operadores ---------------------------- */

PyObject *py_extrude(PyObject *, PyObject *args)
{
  BDROID_NEED_MESH();
  double offset = 0.4;
  if (!PyArg_ParseTuple(args, "|d", &offset)) {
    return nullptr;
  }
  return result_or_raise(bdroid_mesh_extrude_selected(g_mesh, (float)offset), "extrude");
}

PyObject *py_inset(PyObject *, PyObject *args)
{
  BDROID_NEED_MESH();
  double thickness = 0.2, depth = 0.0;
  if (!PyArg_ParseTuple(args, "|dd", &thickness, &depth)) {
    return nullptr;
  }
  return result_or_raise(
      bdroid_mesh_inset_selected(g_mesh, (float)thickness, (float)depth), "inset");
}

PyObject *py_bevel(PyObject *, PyObject *args)
{
  BDROID_NEED_MESH();
  double offset = 0.1;
  int segments = 2;
  if (!PyArg_ParseTuple(args, "|di", &offset, &segments)) {
    return nullptr;
  }
  return result_or_raise(
      bdroid_mesh_bevel_selected(g_mesh, (float)offset, segments), "bevel");
}

PyObject *py_subdivide(PyObject *, PyObject *args)
{
  BDROID_NEED_MESH();
  int cuts = 1;
  if (!PyArg_ParseTuple(args, "|i", &cuts)) {
    return nullptr;
  }
  return result_or_raise(bdroid_mesh_subdivide_selected(g_mesh, cuts), "subdivide");
}

PyObject *py_loop_cut(PyObject *, PyObject *args)
{
  BDROID_NEED_MESH();
  int face = 0, cuts = 1;
  double x = 0.0, y = 0.0, z = 0.0;
  if (!PyArg_ParseTuple(args, "i|dddi", &face, &x, &y, &z, &cuts)) {
    return nullptr;
  }
  const float point[3] = {(float)x, (float)y, (float)z};
  return result_or_raise(bdroid_mesh_loop_cut(g_mesh, face, point, cuts), "loop_cut");
}

PyObject *py_smooth(PyObject *, PyObject *args)
{
  BDROID_NEED_MESH();
  double factor = 0.5;
  if (!PyArg_ParseTuple(args, "|d", &factor)) {
    return nullptr;
  }
  return result_or_raise(bdroid_mesh_smooth_selected(g_mesh, (float)factor), "smooth");
}

PyObject *py_delete(PyObject *, PyObject *)
{
  BDROID_NEED_MESH();
  return result_or_raise(bdroid_mesh_delete_selected(g_mesh), "delete");
}

/* ------------------------- transformações -------------------------- */

PyObject *py_rotate(PyObject *, PyObject *args)
{
  BDROID_NEED_MESH();
  double angle = 0.0;
  PyObject *axis_obj = Py_None;
  if (!PyArg_ParseTuple(args, "d|O", &angle, &axis_obj)) {
    return nullptr;
  }
  int axis = 2;
  if (!parse_axis(axis_obj, &axis)) {
    return nullptr;
  }
  return result_or_raise(bdroid_mesh_rotate_selected(g_mesh, (float)angle, axis), "rotate");
}

PyObject *py_scale(PyObject *, PyObject *args)
{
  BDROID_NEED_MESH();
  double factor = 1.0;
  PyObject *axis_obj = Py_None;
  if (!PyArg_ParseTuple(args, "d|O", &factor, &axis_obj)) {
    return nullptr;
  }
  if (axis_obj == Py_None) {
    return result_or_raise(bdroid_mesh_scale_selected(g_mesh, (float)factor), "scale");
  }
  int axis = 2;
  if (!parse_axis(axis_obj, &axis)) {
    return nullptr;
  }
  return result_or_raise(
      bdroid_mesh_scale_selected_axis(g_mesh, (float)factor, axis), "scale");
}

PyObject *py_mirror(PyObject *, PyObject *args)
{
  BDROID_NEED_MESH();
  PyObject *axis_obj = Py_None;
  double merge_dist = 1e-4;
  if (!PyArg_ParseTuple(args, "|Od", &axis_obj, &merge_dist)) {
    return nullptr;
  }
  int axis = 0;
  if (!parse_axis(axis_obj, &axis)) {
    return nullptr;
  }
  return result_or_raise(
      bdroid_mesh_mirror_selected(g_mesh, axis, (float)merge_dist), "mirror");
}

PyObject *py_solidify(PyObject *, PyObject *args)
{
  BDROID_NEED_MESH();
  double thickness = 0.15;
  if (!PyArg_ParseTuple(args, "|d", &thickness)) {
    return nullptr;
  }
  return result_or_raise(bdroid_mesh_solidify_selected(g_mesh, (float)thickness), "solidify");
}

PyObject *py_triangulate(PyObject *, PyObject *)
{
  BDROID_NEED_MESH();
  return result_or_raise(bdroid_mesh_triangulate_selected(g_mesh), "triangulate");
}

PyObject *py_wireframe(PyObject *, PyObject *args)
{
  BDROID_NEED_MESH();
  double thickness = 0.03;
  if (!PyArg_ParseTuple(args, "|d", &thickness)) {
    return nullptr;
  }
  return result_or_raise(bdroid_mesh_wireframe_selected(g_mesh, (float)thickness), "wireframe");
}

PyObject *py_spin(PyObject *, PyObject *args)
{
  BDROID_NEED_MESH();
  double angle = 6.2831853;
  int steps = 12;
  PyObject *axis_obj = Py_None;
  if (!PyArg_ParseTuple(args, "|diO", &angle, &steps, &axis_obj)) {
    return nullptr;
  }
  int axis = 2;
  if (!parse_axis(axis_obj, &axis)) {
    return nullptr;
  }
  return result_or_raise(
      bdroid_mesh_spin_selected(g_mesh, (float)angle, steps, axis), "spin");
}

PyObject *py_flatten(PyObject *, PyObject *args)
{
  BDROID_NEED_MESH();
  double factor = 1.0;
  if (!PyArg_ParseTuple(args, "|d", &factor)) {
    return nullptr;
  }
  return result_or_raise(bdroid_mesh_flatten_selected(g_mesh, (float)factor), "flatten");
}

/* ---------------------------- histórico ---------------------------- */

PyObject *py_push_undo(PyObject *, PyObject *)
{
  BDROID_NEED_MESH();
  return PyBool_FromLong(bdroid_mesh_push_undo(g_mesh));
}

PyObject *py_undo(PyObject *, PyObject *)
{
  BDROID_NEED_MESH();
  return PyBool_FromLong(bdroid_mesh_undo(g_mesh));
}

PyObject *py_redo(PyObject *, PyObject *)
{
  BDROID_NEED_MESH();
  return PyBool_FromLong(bdroid_mesh_redo(g_mesh));
}

/* --------------------------- exportação ---------------------------- */

PyObject *py_export(PyObject *, PyObject *args)
{
  BDROID_NEED_MESH();
  const char *fmt = "obj";
  const char *path = nullptr;
  int selected_only = 0;
  if (!PyArg_ParseTuple(args, "s|sp", &path, &fmt, &selected_only)) {
    return nullptr;
  }

  int ok = 0;
  if (std::strcmp(fmt, "obj") == 0) {
    ok = bdroid_mesh_export_obj_ex(g_mesh, path, "bdroid_mesh", selected_only);
  }
  else if (std::strcmp(fmt, "stl") == 0) {
    ok = bdroid_mesh_export_stl_ex(g_mesh, path, "bdroid_mesh", selected_only);
  }
  else if (std::strcmp(fmt, "glb") == 0) {
    ok = bdroid_mesh_export_glb_ex(g_mesh, path, "bdroid_mesh", selected_only);
  }
  else {
    PyErr_Format(PyExc_ValueError, "formato desconhecido: %s", fmt);
    return nullptr;
  }
  return result_or_raise(ok, "export");
}

PyObject *py_import_obj(PyObject *, PyObject *args)
{
  BDROID_NEED_MESH();
  const char *path = nullptr;
  if (!PyArg_ParseTuple(args, "s", &path)) {
    return nullptr;
  }
  const int faces = bdroid_mesh_import_obj(g_mesh, path);
  if (faces <= 0) {
    PyErr_Format(PyExc_IOError, "nao foi possivel importar %s", path);
    return nullptr;
  }
  return PyLong_FromLong(faces);
}

/* ----------------------------- módulo ------------------------------ */

PyMethodDef kMethods[] = {
    {"_capture", py_capture, METH_VARARGS, "Saída do script (uso interno)."},
    {"clear", py_clear, METH_NOARGS, "Remove toda a geometria."},
    {"cube", py_cube, METH_VARARGS, "cube(size=2.0)"},
    {"sphere", py_sphere, METH_VARARGS, "sphere(radius=1.2, u=24, v=12)"},
    {"ico_sphere", py_ico_sphere, METH_VARARGS, "ico_sphere(radius=1.2, subdivisions=2)"},
    {"cone", py_cone, METH_VARARGS, "cone(radius1=1.2, radius2=0.0, depth=2.0, segments=24)"},
    {"circle", py_circle, METH_VARARGS, "circle(radius=1.2, segments=24, cap=1)"},
    {"grid", py_grid, METH_VARARGS, "grid(x=4, y=4, size=2.0)"},
    {"monkey", py_monkey, METH_VARARGS, "monkey(size=2.0)"},
    {"counts", py_counts, METH_NOARGS, "Dict com verts, edges, faces e selected."},
    {"bounds", py_bounds, METH_NOARGS, "((minx,miny,minz),(maxx,maxy,maxz)) ou None."},
    {"select_all", py_select_all, METH_VARARGS, "select_all(on=True)"},
    {"select", py_select, METH_VARARGS, "select(face, on=True)"},
    {"extrude", py_extrude, METH_VARARGS, "extrude(offset=0.4)"},
    {"inset", py_inset, METH_VARARGS, "inset(thickness=0.2, depth=0.0)"},
    {"bevel", py_bevel, METH_VARARGS, "bevel(offset=0.1, segments=2)"},
    {"subdivide", py_subdivide, METH_VARARGS, "subdivide(cuts=1)"},
    {"loop_cut", py_loop_cut, METH_VARARGS, "loop_cut(face, x=0, y=0, z=0, cuts=1)"},
    {"smooth", py_smooth, METH_VARARGS, "smooth(factor=0.5)"},
    {"delete", py_delete, METH_NOARGS, "Apaga as faces selecionadas."},
    {"rotate", py_rotate, METH_VARARGS, "rotate(angle, axis='Z')"},
    {"scale", py_scale, METH_VARARGS, "scale(factor, axis=None)"},
    {"mirror", py_mirror, METH_VARARGS, "mirror(axis='X', merge=1e-4)"},
    {"solidify", py_solidify, METH_VARARGS, "solidify(thickness=0.15)"},
    {"triangulate", py_triangulate, METH_NOARGS, "Triangula a seleção."},
    {"wireframe", py_wireframe, METH_VARARGS, "wireframe(thickness=0.03)"},
    {"spin", py_spin, METH_VARARGS, "spin(angle=2pi, steps=12, axis='Z')"},
    {"flatten", py_flatten, METH_VARARGS, "flatten(factor=1.0)"},
    {"push_undo", py_push_undo, METH_NOARGS, "Empilha um snapshot da malha."},
    {"undo", py_undo, METH_NOARGS, "Desfaz a última edição."},
    {"redo", py_redo, METH_NOARGS, "Refaz a última edição desfeita."},
    {"export", py_export, METH_VARARGS, "export(path, fmt='obj', selected_only=False)"},
    {"import_obj", py_import_obj, METH_VARARGS, "import_obj(path) -> faces"},
    {nullptr, nullptr, 0, nullptr},
};

PyModuleDef kModule = {
    PyModuleDef_HEAD_INIT,
    "bdroid",
    "Acesso à malha do Bdroid a partir do script.",
    -1,
    kMethods,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
};

const char *kCaptureBootstrap =
    "import sys, bdroid\n"
    "class _BdroidCapture:\n"
    "    def write(self, text):\n"
    "        bdroid._capture(str(text))\n"
    "        return len(text)\n"
    "    def flush(self):\n"
    "        pass\n"
    "sys.stdout = _BdroidCapture()\n"
    "sys.stderr = _BdroidCapture()\n"
    "del _BdroidCapture\n";

int run_source(const char *source, const char *filename, char *r_err, int err_len)
{
  g_output.clear();

  PyObject *module = PyImport_AddModule("__main__");
  if (module == nullptr) {
    set_error(r_err, err_len, "sem __main__");
    return 0;
  }
  PyObject *globals = PyModule_GetDict(module);
  PyObject *result = PyRun_String(source, Py_file_input, globals, globals);
  if (result == nullptr) {
    PyErr_Print(); /* escreve em sys.stderr, que é o nosso buffer */
    copy_last_line(r_err, err_len);
    if (r_err != nullptr && err_len > 0 && r_err[0] == '\0' && filename != nullptr) {
      std::snprintf(r_err, (size_t)err_len, "erro em %s", filename);
    }
    return 0;
  }
  Py_DECREF(result);
  if (r_err != nullptr && err_len > 0) {
    r_err[0] = '\0';
  }
  return 1;
}

}  // namespace

extern "C" {

PyMODINIT_FUNC PyInit_bdroid(void)
{
  return PyModule_Create(&kModule);
}

int bdroid_python_available(void)
{
  return 1;
}

/** O PyConfig só aceita wchar_t: decodifica o caminho como UTF-8. */
static bool to_wide(const char *text, std::wstring &r_out)
{
  if (text == nullptr) {
    return false;
  }
  r_out.clear();
  const unsigned char *p = (const unsigned char *)text;
  while (*p != 0) {
    unsigned code;
    int extra;
    if (*p < 0x80) {
      code = *p;
      extra = 0;
    }
    else if ((*p & 0xE0) == 0xC0) {
      code = *p & 0x1F;
      extra = 1;
    }
    else if ((*p & 0xF0) == 0xE0) {
      code = *p & 0x0F;
      extra = 2;
    }
    else if ((*p & 0xF8) == 0xF0) {
      code = *p & 0x07;
      extra = 3;
    }
    else {
      return false;
    }
    ++p;
    for (int i = 0; i < extra; ++i, ++p) {
      if ((*p & 0xC0) != 0x80) {
        return false;
      }
      code = (code << 6) | (*p & 0x3F);
    }
    r_out.push_back((wchar_t)code);
  }
  return true;
}

/** Sobe o interpretador com `home` explícito (Android) ou o padrão (host). */
static bool initialize(const char *home)
{
  PyImport_AppendInittab("bdroid", PyInit_bdroid);

  if (home == nullptr || home[0] == 0) {
    Py_InitializeEx(0);
    return true;
  }

  std::wstring whome;
  if (!to_wide(home, whome)) {
    return false;
  }

  PyConfig config;
  PyConfig_InitPythonConfig(&config);
  config.install_signal_handlers = 0;

  PyStatus status = PyConfig_SetString(&config, &config.home, whome.c_str());
  if (!PyStatus_Exception(status)) {
    config.module_search_paths_set = 1;
    status = PyWideStringList_Append(&config.module_search_paths, whome.c_str());
  }

  /* `lib-dynload`: extensões (.so) da biblioteca padrão. */
  if (!PyStatus_Exception(status)) {
    std::wstring dynload = whome + L"/lib-dynload";
    status = PyWideStringList_Append(&config.module_search_paths, dynload.c_str());
  }

  /* O diretório pai tem os scripts do usuário (script.py), para o script poder
   * importar módulos vizinhos. */
  if (!PyStatus_Exception(status)) {
    const size_t cut = whome.find_last_of(L"/\\");
    if (cut != std::wstring::npos && cut > 0) {
      const std::wstring parent = whome.substr(0, cut);
      status = PyWideStringList_Append(&config.module_search_paths, parent.c_str());
    }
  }

  if (!PyStatus_Exception(status)) {
    status = Py_InitializeFromConfig(&config);
  }
  PyConfig_Clear(&config);

  return !PyStatus_Exception(status) && Py_IsInitialized() != 0;
}

int bdroid_python_init(BdroidMesh *mesh, const char *home)
{
  g_mesh = mesh;
  if (g_ready) {
    return 1;
  }

  if (!initialize(home)) {
    return 0;
  }

  char err[512];
  if (!run_source(kCaptureBootstrap, "<bdroid>", err, (int)sizeof(err))) {
    return 0;
  }
  g_ready = true;
  return 1;
}

int bdroid_python_run(const char *source, const char *filename, char *r_err, int err_len)
{
  if (!g_ready) {
    set_error(r_err, err_len, "python nao inicializado");
    return 0;
  }
  if (source == nullptr) {
    set_error(r_err, err_len, "script vazio");
    return 0;
  }
  return run_source(source, filename, r_err, err_len);
}

int bdroid_python_run_file(const char *path, char *r_err, int err_len)
{
  if (!g_ready) {
    set_error(r_err, err_len, "python nao inicializado");
    return 0;
  }
  std::FILE *file = std::fopen(path, "rb");
  if (file == nullptr) {
    set_error(r_err, err_len, "nao abriu o script");
    return 0;
  }

  std::string source;
  char chunk[4096];
  size_t read = 0;
  while ((read = std::fread(chunk, 1, sizeof(chunk), file)) > 0) {
    source.append(chunk, read);
  }
  std::fclose(file);

  return run_source(source.c_str(), path, r_err, err_len);
}

int bdroid_python_output(char *buf, int len)
{
  if (buf == nullptr || len <= 0) {
    return (int)g_output.size();
  }
  std::snprintf(buf, (size_t)len, "%s", g_output.c_str());
  return (int)g_output.size();
}

void bdroid_python_shutdown(void)
{
  if (!g_ready) {
    return;
  }
  g_ready = false;
  g_mesh = nullptr;
  Py_FinalizeEx();
}

}  // extern "C"

#else /* !BDROID_WITH_PYTHON */

extern "C" {

int bdroid_python_available(void)
{
  return 0;
}

int bdroid_python_init(BdroidMesh *, const char *)
{
  return 0;
}

int bdroid_python_run(const char *, const char *, char *r_err, int err_len)
{
  if (r_err != nullptr && err_len > 0) {
    std::snprintf(r_err, (size_t)err_len, "python nao compilado");
  }
  return 0;
}

int bdroid_python_run_file(const char *, char *r_err, int err_len)
{
  if (r_err != nullptr && err_len > 0) {
    std::snprintf(r_err, (size_t)err_len, "python nao compilado");
  }
  return 0;
}

int bdroid_python_output(char *, int)
{
  return 0;
}

void bdroid_python_shutdown(void)
{
}

}  // extern "C"

#endif /* BDROID_WITH_PYTHON */
