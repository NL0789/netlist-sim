/* SPDX-FileCopyrightText: 2026 Netlist Tree Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup spnode
 *
 * Generate the textual Netlist representation from a Netlist node tree.
 */

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <queue>
#include <string>
#include <string_view>
#include <utility>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include <fmt/format.h>
#include <fmt/ranges.h>

#include "BKE_context.hh"
#include "BKE_idprop.hh"
#include "BLI_listbase_wrapper.hh"
#include "BLI_string_ref.hh"
#include "BLI_utildefines.h"
#include "BKE_lib_id.hh"
#include "BKE_main.hh"
#include "BKE_node.hh"
#include "BKE_node_runtime.hh"
#include "BKE_report.hh"
#include "BKE_text.h"

#include "DNA_ID.h"
#include "DNA_node_types.h"
#include "DNA_screen_types.h"
#include "DNA_space_types.h"
#include "DNA_text_types.h"

#include "ED_node_c.hh"
#include "ED_screen.hh"

#include "RNA_access.hh"

#include "WM_api.hh"
#include "WM_types.hh"

#include "node_intern.hh"

namespace blender::ed::space_node {

enum class NetlistNodeKind {
  Unknown,
  Frame,
  Reroute,
  Input,
  Output,
  Constant,
  Not,
  And,
  Or,
  Nand,
  Xor,
  Mux,
  Concat,
  Select,
  Slice,
  Reg,
  Rom,
  Ram,
  GroupInput,
  GroupOutput,
  Group,
};

static NetlistNodeKind netlist_node_kind(const bNode &node)
{
  if (node.is_group_input()) {
    return NetlistNodeKind::GroupInput;
  }
  if (node.is_group_output()) {
    return NetlistNodeKind::GroupOutput;
  }
  if (node.typeinfo == nullptr) {
    return NetlistNodeKind::Unknown;
  }

  if (node.typeinfo->idname == "NodeFrame"_ustr) {
    return NetlistNodeKind::Frame;
  }
  if (node.typeinfo->idname == "NodeReroute"_ustr) {
    return NetlistNodeKind::Reroute;
  }
  if (node.typeinfo->idname == "NetlistNodeInput"_ustr) {
    return NetlistNodeKind::Input;
  }
  if (node.typeinfo->idname == "NetlistNodeOutput"_ustr) {
    return NetlistNodeKind::Output;
  }
  if (node.typeinfo->idname == "NetlistNodeConstant"_ustr) {
    return NetlistNodeKind::Constant;
  }
  if (node.typeinfo->idname == "NetlistNodeNot"_ustr) {
    return NetlistNodeKind::Not;
  }
  if (node.typeinfo->idname == "NetlistNodeAnd"_ustr) {
    return NetlistNodeKind::And;
  }
  if (node.typeinfo->idname == "NetlistNodeOr"_ustr) {
    return NetlistNodeKind::Or;
  }
  if (node.typeinfo->idname == "NetlistNodeNand"_ustr) {
    return NetlistNodeKind::Nand;
  }
  if (node.typeinfo->idname == "NetlistNodeXor"_ustr) {
    return NetlistNodeKind::Xor;
  }
  if (node.typeinfo->idname == "NetlistNodeMux"_ustr) {
    return NetlistNodeKind::Mux;
  }
  if (node.typeinfo->idname == "NetlistNodeConcat"_ustr) {
    return NetlistNodeKind::Concat;
  }
  if (node.typeinfo->idname == "NetlistNodeSelect"_ustr) {
    return NetlistNodeKind::Select;
  }
  if (node.typeinfo->idname == "NetlistNodeSlice"_ustr) {
    return NetlistNodeKind::Slice;
  }
  if (node.typeinfo->idname == "NetlistNodeReg"_ustr) {
    return NetlistNodeKind::Reg;
  }
  if (node.typeinfo->idname == "NetlistNodeRom"_ustr) {
    return NetlistNodeKind::Rom;
  }
  if (node.typeinfo->idname == "NetlistNodeRam"_ustr) {
    return NetlistNodeKind::Ram;
  }
  if (node.typeinfo->idname == "NetlistNodeGroup"_ustr) {
    return NetlistNodeKind::Group;
  }
  return NetlistNodeKind::Unknown;
}

static const NodeNetlistData *netlist_node_data(const bNode &node)
{
  return static_cast<const NodeNetlistData *>(node.storage);
}

static const bNodeSocket *first_socket(const ListBaseT<bNodeSocket> &sockets)
{
  for (const bNodeSocket &socket : sockets) {
    return &socket;
  }
  return nullptr;
}

static const bNodeSocket *find_input_socket(const bNode &node, const char *name)
{
  for (const bNodeSocket &socket : node.inputs) {
    if (STREQ(socket.name, name)) {
      return &socket;
    }
  }
  return nullptr;
}

using InputLinks = std::unordered_map<const bNodeSocket *, const bNodeLink *>;

static const bNodeLink *find_input_link(const InputLinks &links, const bNodeSocket &socket)
{
  const auto it = links.find(&socket);
  return it == links.end() ? nullptr : it->second;
}

static bool is_state_socket(const bNodeSocket &socket)
{
  return socket.typeinfo != nullptr &&
         socket.typeinfo->idname == "NodeSocketNetlistState"_ustr;
}

static bool is_netlist_value_socket(const bNodeSocket &socket)
{
  return socket.typeinfo != nullptr &&
         (socket.typeinfo->idname == "NodeSocketNetlistSignal"_ustr ||
          socket.typeinfo->idname == "NodeSocketNetlistState"_ustr);
}

/* Unlinked Netlist sockets expose a binary-string default value in the node editor. */
static std::string netlist_socket_default_value(const bNodeSocket &socket)
{
  if (!is_netlist_value_socket(socket)) {
    return {};
  }

  const bNodeSocketValueString *value = socket.default_value_typed<bNodeSocketValueString>();
  return value == nullptr ? std::string() : std::string(value->value);
}

static const bNodeSocket *resolve_source_socket(const bNodeSocket &output_socket,
                                                const InputLinks &links,
                                                const std::unordered_map<const bNode *, NetlistNodeKind>
                                                    &kinds,
                                                std::unordered_set<const bNode *> &visited,
                                                std::string &r_error)
{
  const bNode &node = output_socket.owner_node();
  const auto kind_it = kinds.find(&node);
  const NetlistNodeKind kind = kind_it == kinds.end() ? netlist_node_kind(node) : kind_it->second;
  if (kind != NetlistNodeKind::Reroute) {
    return &output_socket;
  }

  if (!visited.insert(&node).second) {
    r_error = "A reroute cycle was found while resolving a signal.";
    return nullptr;
  }

  const bNodeSocket *input_socket = first_socket(node.inputs);
  if (input_socket == nullptr) {
    r_error = "A reroute node has no input socket.";
    return nullptr;
  }

  const bNodeLink *link = find_input_link(links, *input_socket);
  if (link == nullptr) {
    if (r_error.empty()) {
      r_error = fmt::format("Reroute node '{}' has an unconnected input socket.", node.name);
    }
    return nullptr;
  }
  return resolve_source_socket(*link->fromsock, links, kinds, visited, r_error);
}

static const bNodeSocket *resolve_source_socket(const bNodeSocket &output_socket,
                                                const InputLinks &links,
                                                const std::unordered_map<const bNode *, NetlistNodeKind>
                                                    &kinds,
                                                std::string &r_error)
{
  std::unordered_set<const bNode *> visited;
  return resolve_source_socket(output_socket, links, kinds, visited, r_error);
}

static bool is_binary_literal(const std::string &value)
{
  if (value.empty()) {
    return false;
  }
  for (const char character : value) {
    if (character != '0' && character != '1') {
      return false;
    }
  }
  return true;
}

static bool is_valid_identifier(const std::string &identifier)
{
  if (identifier.empty()) {
    return false;
  }
  const auto is_first = [](const unsigned char character) {
    return std::isalpha(character) || character == '_';
  };
  const auto is_rest = [](const unsigned char character) {
    return std::isalnum(character) || character == '_';
  };

  if (!is_first(static_cast<unsigned char>(identifier[0]))) {
    return false;
  }
  for (const char character : std::string_view(identifier).substr(1)) {
    if (!is_rest(static_cast<unsigned char>(character))) {
      return false;
    }
  }

  static const std::unordered_set<std::string> reserved = {
      "INPUT", "OUTPUT", "VAR", "IN", "NOT", "AND", "OR", "NAND", "XOR",
      "MUX",   "CONCAT", "SELECT", "SLICE", "REG", "ROM", "RAM"};
  return !reserved.contains(identifier);
}

static std::string signal_name(const bNode &node)
{
  const NodeNetlistData *data = netlist_node_data(node);
  return data && data->signal_name ? data->signal_name : "";
}

static std::string constant_value(const bNode &node)
{
  const NodeNetlistData *data = netlist_node_data(node);
  if (data == nullptr || data->value == nullptr || data->value[0] == '\0') {
    return "0";
  }
  return data->value;
}

struct NetlistGroupSocketValue {
  std::string expression;
  int width = 0;
};

struct NetlistGroupCompileResult {
  std::unordered_map<std::string, NetlistGroupSocketValue> outputs;
  std::vector<std::string> equations;
  std::vector<std::pair<std::string, int>> variables;
  bool cacheable = true;
};

struct NetlistCodegenSharedState {
  std::unordered_set<std::string> used_names;
  std::unordered_map<std::string, std::shared_ptr<const NetlistGroupCompileResult>> group_cache;
  /* Track emitted groups across nested generators to avoid duplicate equations. */
  std::unordered_set<std::string> emitted_group_cache_keys;
  std::unordered_set<std::string> compiling_group_trees;
};

struct NetlistGroupInstance {
  std::shared_ptr<const NetlistGroupCompileResult> result;
  std::string cache_key;
  bool cacheable = false;
};

class NetlistCodeGenerator {
 public:
  explicit NetlistCodeGenerator(const bNodeTree &tree)
      : tree_(tree),
        shared_(std::make_shared<NetlistCodegenSharedState>()),
        used_names_(shared_->used_names)
  {
  }

  bool generate(std::string &r_code, std::string &r_error)
  {
    error_ = &r_error;
    std::vector<const bNode *> ordered_nodes;
    if (!prepare_graph(ordered_nodes)) {
      return false;
    }

    std::vector<std::string> equations;
    if (!generate_equations(ordered_nodes, equations)) {
      return false;
    }
    if (!collect_variables()) {
      return false;
    }

    r_code = format_netlist(equations);
    return true;
  }

 private:
  NetlistCodeGenerator(const bNodeTree &tree,
                       std::shared_ptr<NetlistCodegenSharedState> shared,
                       std::unordered_map<std::string, NetlistGroupSocketValue> group_inputs)
      : tree_(tree),
        shared_(std::move(shared)),
        used_names_(shared_->used_names),
        group_inputs_(std::move(group_inputs)),
        is_group_tree_(true)
  {
  }

  const bNodeTree &tree_;
  std::string *error_ = nullptr;
  std::shared_ptr<NetlistCodegenSharedState> shared_;
  std::unordered_set<std::string> &used_names_;
  std::unordered_map<std::string, NetlistGroupSocketValue> group_inputs_;
  std::unordered_map<const bNode *, NetlistGroupInstance> group_results_by_node_;
  std::unordered_map<const bNodeTree *, std::unordered_set<std::string>> used_group_input_cache_;
  std::unordered_set<const bNode *> group_output_nodes_;
  bool is_group_tree_ = false;
  bool cacheable_ = true;

  bool prepare_graph(std::vector<const bNode *> &r_ordered_nodes)
  {
    return collect_nodes() && collect_links() && validate_input_sockets() && collect_ports() &&
           build_symbols() && topological_order(r_ordered_nodes);
  }

  bool group_input_is_used(const bNode &group_node, const bNodeSocket &instance_socket)
  {
    if (group_node.id == nullptr || GS(group_node.id->name) != ID_NT) {
      return true;
    }
    const bNodeTree *group_tree = reinterpret_cast<const bNodeTree *>(group_node.id);
    if (group_tree->type != NTREE_NETLIST) {
      return true;
    }

    auto cache_it = used_group_input_cache_.find(group_tree);
    if (cache_it == used_group_input_cache_.end()) {
      group_tree->ensure_topology_cache();
      std::unordered_set<std::string> used_identifiers;
      for (const bNode *group_input_node : group_tree->group_input_nodes()) {
        for (const bNodeSocket &output_socket : group_input_node->outputs) {
          if (output_socket.is_directly_linked()) {
            used_identifiers.insert(output_socket.identifier);
          }
        }
      }
      cache_it = used_group_input_cache_
                     .emplace(group_tree, std::move(used_identifiers))
                     .first;
    }
    return cache_it->second.contains(instance_socket.identifier);
  }

  bool generate_group(NetlistGroupCompileResult &r_result)
  {
    std::vector<const bNode *> ordered_nodes;
    if (!prepare_graph(ordered_nodes)) {
      return false;
    }

    if (!generate_equations(ordered_nodes, r_result.equations) || !collect_variables()) {
      return false;
    }

    const bNode *group_output = tree_.group_output_node();
    if (group_output == nullptr) {
      return fail(fmt::format("Netlist node group '{}' has no active Group Output node.",
                              BKE_id_name(tree_.id)));
    }

    for (const bNodeSocket &socket : group_output->inputs) {
      if (!socket.is_available() ||
          (find_input_link(input_links_, socket) == nullptr &&
           netlist_socket_default_value(socket).empty()))
      {
        continue;
      }
      const int width = input_width(socket);
      if (width < 1) {
        return false;
      }
      const std::string expression = input_expression(socket);
      if (!error_->empty()) {
        return false;
      }
      r_result.outputs.emplace(std::string(socket.identifier),
                               NetlistGroupSocketValue{expression, width});
    }

    for (const std::string &name : variable_names_) {
      r_result.variables.emplace_back(name, variable_widths_.at(name));
    }
    r_result.cacheable = cacheable_;
    return true;
  }

  InputLinks input_links_;
  std::unordered_map<const bNode *, NetlistNodeKind> kinds_;
  std::vector<const bNode *> input_nodes_;
  std::vector<const bNode *> output_nodes_;
  std::vector<const bNode *> operation_nodes_;
  std::vector<std::string> input_names_;
  std::vector<std::string> output_names_;
  std::unordered_map<const bNode *, std::vector<std::string>> output_targets_;
  std::unordered_map<const bNode *, std::string> output_constants_;
  std::unordered_map<const bNode *, std::string> symbols_;
  std::unordered_map<const bNodeSocket *, int> width_cache_;
  std::unordered_set<const bNode *> width_visiting_;
  int width_query_depth_ = 0;
  std::vector<std::string> variable_names_;
  std::unordered_map<std::string, int> variable_widths_;
  bool fail(const std::string &message)
  {
    if (error_->empty()) {
      *error_ = message;
    }
    return false;
  }

  bool collect_nodes()
  {
    for (const bNode &node : tree_.nodes) {
      const NetlistNodeKind kind = netlist_node_kind(node);
      kinds_.emplace(&node, kind);

      switch (kind) {
        case NetlistNodeKind::Frame:
        case NetlistNodeKind::Reroute:
          break;
        case NetlistNodeKind::Input:
          if (is_group_tree_) {
            return fail(fmt::format(
                "Input node '{}' is inside a Netlist node group. Use a Group Input node to expose "
                "the signal.",
                node.name));
          }
          input_nodes_.push_back(&node);
          break;
        case NetlistNodeKind::Output:
          if (is_group_tree_) {
            return fail(fmt::format(
                "Output node '{}' is inside a Netlist node group. Use a Group Output node to "
                "expose the signal.",
                node.name));
          }
          output_nodes_.push_back(&node);
          break;
        case NetlistNodeKind::GroupInput:
        case NetlistNodeKind::GroupOutput:
          break;
        case NetlistNodeKind::Group:
          operation_nodes_.push_back(&node);
          break;
        case NetlistNodeKind::Constant:
        case NetlistNodeKind::Not:
        case NetlistNodeKind::And:
        case NetlistNodeKind::Or:
        case NetlistNodeKind::Nand:
        case NetlistNodeKind::Xor:
        case NetlistNodeKind::Mux:
        case NetlistNodeKind::Concat:
        case NetlistNodeKind::Select:
        case NetlistNodeKind::Slice:
        case NetlistNodeKind::Reg:
        case NetlistNodeKind::Ram:
          operation_nodes_.push_back(&node);
          break;
        case NetlistNodeKind::Rom:
          return fail(fmt::format(
              "ROM node '{}' cannot be generated because ROM initialization data is not "
              "implemented yet.",
              node.name));
        case NetlistNodeKind::Unknown:
          return fail(fmt::format("Unsupported node type on node '{}'.", node.name));
      }
    }
    return true;
  }

  bool collect_links()
  {
    for (const bNodeLink &link : tree_.links) {
      if (!link.is_used()) {
        continue;
      }
      if (link.tosock == nullptr || link.fromsock == nullptr) {
        return fail("A link is missing a source or destination socket.");
      }
      if (!input_links_.emplace(link.tosock, &link).second) {
        return fail(fmt::format("Input socket '{}' has multiple links.", link.tosock->name));
      }
    }
    return true;
  }

  bool validate_input_sockets()
  {
    for (const bNode &node : tree_.nodes) {
      const NetlistNodeKind kind = kinds_.at(&node);
      if (kind == NetlistNodeKind::Group || kind == NetlistNodeKind::GroupOutput) {
        /* Group instance inputs are validated only when the corresponding Group Input output
         * is actually used inside the referenced tree. */
        continue;
      }
      for (const bNodeSocket &socket : node.inputs) {
        if (find_input_link(input_links_, socket) != nullptr) {
          continue;
        }

        /* Reroutes only forward a linked signal. Operation inputs and the Output node's Signal
         * input may instead use a binary value entered directly in the socket field. */
        if (kind == NetlistNodeKind::Reroute ||
            (kind != NetlistNodeKind::Output && !is_operation(kind)))
        {
          return fail(fmt::format(
              "Input socket '{}' on node '{}' is not connected.",
              socket.name,
              node.name));
        }

        const std::string value = netlist_socket_default_value(socket);
        if (value.empty()) {
          return fail(fmt::format(
              "Input socket '{}' on node '{}' is neither connected nor assigned a binary "
              "constant.",
              socket.name,
              node.name));
        }
        if (!is_binary_literal(value)) {
          return fail(fmt::format(
              "Default value '{}' on input socket '{}' of node '{}' is not a binary value.",
              value,
              socket.name,
              node.name));
        }
      }
    }
    return true;
  }

  bool add_external_name(const std::string &name,
                         std::vector<std::string> &names,
                         const char *description)
  {
    if (!is_valid_identifier(name)) {
      return fail(fmt::format("{} name '{}' is not a valid Netlist identifier.",
                              description,
                              name));
    }
    if (std::find(names.begin(), names.end(), name) != names.end()) {
      return fail(fmt::format("Duplicate {} name '{}'.", description, name));
    }
    names.push_back(name);
    used_names_.insert(name);
    return true;
  }

  bool collect_ports()
  {
    for (const bNode *node : input_nodes_) {
      const std::string name = signal_name(*node);
      if (!add_external_name(name, input_names_, "Input")) {
        return false;
      }
    }
    for (const bNode *node : output_nodes_) {
      const std::string name = signal_name(*node);
      if (!add_external_name(name, output_names_, "Output")) {
        return false;
      }

      const bNodeSocket *input = find_input_socket(*node, "Signal");
      if (input == nullptr) {
        return fail(fmt::format("Output node '{}' has no Signal input.", node->name));
      }
      const bNodeLink *link = find_input_link(input_links_, *input);
      if (link == nullptr) {
        const std::string value = netlist_socket_default_value(*input);
        if (!is_binary_literal(value)) {
          return fail(fmt::format(
              "Output socket on node '{}' must be connected or contain a binary constant.",
              node->name));
        }
        if (std::find(input_names_.begin(), input_names_.end(), name) != input_names_.end()) {
          return fail(fmt::format(
              "Output '{}' reuses an input name but is assigned a constant.", name));
        }
        output_constants_[node] = value;
        continue;
      }

      const bNodeSocket *source = resolve_source_socket(*link->fromsock,
                                                         input_links_,
                                                         kinds_,
                                                         *error_);
      if (source == nullptr) {
        if (error_->empty()) {
          return fail(fmt::format(
              "Could not resolve the source of output '{}' on node '{}'.", name, node->name));
        }
        return false;
      }

      const bNode &source_node = source->owner_node();
      const NetlistNodeKind source_kind = kinds_.at(&source_node);
      if (source_kind == NetlistNodeKind::Input) {
        if (signal_name(source_node) != name) {
          return fail(fmt::format(
              "Output '{}' is connected directly to input '{}'. The Netlist syntax has no wire "
              "alias operation, so direct input/output connections must use the same name.",
              name,
              signal_name(source_node)));
        }
        continue;
      }
      if (source_kind == NetlistNodeKind::Group) {
        group_output_nodes_.insert(node);
        continue;
      }
      if (!is_operation(source_kind)) {
        return fail(fmt::format("Output '{}' is connected to an unsupported source node '{}'.",
                                name,
                                source_node.name));
      }
      if (std::find(input_names_.begin(), input_names_.end(), name) != input_names_.end()) {
        return fail(fmt::format("Output '{}' reuses an input name but is not connected directly to "
                                "that input.",
                                name));
      }
      output_targets_[&source_node].push_back(name);
    }
    return true;
  }

  static bool is_operation(const NetlistNodeKind kind)
  {
    switch (kind) {
      case NetlistNodeKind::Constant:
      case NetlistNodeKind::Not:
      case NetlistNodeKind::And:
      case NetlistNodeKind::Or:
      case NetlistNodeKind::Nand:
      case NetlistNodeKind::Xor:
      case NetlistNodeKind::Mux:
      case NetlistNodeKind::Concat:
      case NetlistNodeKind::Select:
      case NetlistNodeKind::Slice:
      case NetlistNodeKind::Reg:
      case NetlistNodeKind::Ram:
      case NetlistNodeKind::Group:
        return true;
      default:
        return false;
    }
  }

  std::string make_internal_name()
  {
    for (int index = 0;; index++) {
      const std::string name = fmt::format("_n{}", index);
      if (used_names_.insert(name).second) {
        return name;
      }
    }
  }

  bool build_symbols()
  {
    for (const bNode *node : operation_nodes_) {
      if (kinds_.at(node) == NetlistNodeKind::Group) {
        continue;
      }
      const std::vector<std::string> &targets = output_targets_[node];
      if (targets.size() == 1) {
        symbols_[node] = targets.front();
      }
      else {
        symbols_[node] = make_internal_name();
      }
    }
    return true;
  }

  bool group_instance(const bNode &group_node, const NetlistGroupInstance *&r_instance)
  {
    const auto existing = group_results_by_node_.find(&group_node);
    if (existing != group_results_by_node_.end()) {
      r_instance = &existing->second;
      return true;
    }

    if (group_node.id == nullptr || GS(group_node.id->name) != ID_NT) {
      return fail(fmt::format("Group node '{}' has no valid node tree.", group_node.name));
    }
    const bNodeTree *group_tree = reinterpret_cast<const bNodeTree *>(group_node.id);
    if (group_tree->type != NTREE_NETLIST) {
      return fail(fmt::format("Group '{}' is not a Netlist node tree.", group_node.name));
    }

    group_tree->ensure_topology_cache();
    group_tree->ensure_interface_cache();

    std::unordered_map<std::string, NetlistGroupSocketValue> group_inputs;
    std::string cache_key = fmt::format(
        "{}", reinterpret_cast<std::uintptr_t>(group_tree));

    for (const bNodeTreeInterfaceSocket *interface_socket : group_tree->interface_inputs()) {
      const std::string identifier = interface_socket->identifier;
      const bNodeSocket *instance_socket = group_node.input_by_identifier(
          UString(interface_socket->identifier));
      if (instance_socket == nullptr || !instance_socket->is_available()) {
        return fail(fmt::format("Group node '{}' is missing input '{}'.",
                                group_node.name,
                                interface_socket->name));
      }
      if (!group_input_is_used(group_node, *instance_socket)) {
        continue;
      }
      const int width = input_width(*instance_socket);
      if (width < 1) {
        return false;
      }
      const std::string expression = input_expression(*instance_socket);
      if (!error_->empty()) {
        return false;
      }

      group_inputs.emplace(identifier, NetlistGroupSocketValue{expression, width});
      cache_key += fmt::format("|{}:{}|{}|{}:",
                               identifier.size(),
                               identifier,
                               width,
                               expression.size());
      cache_key += expression;
    }

    const std::string group_tree_key = fmt::format(
        "{}", reinterpret_cast<std::uintptr_t>(group_tree));
    const auto cached = shared_->group_cache.find(cache_key);
    if (cached != shared_->group_cache.end()) {
      NetlistGroupInstance instance{cached->second, cache_key, true};
      const auto inserted = group_results_by_node_.emplace(&group_node, std::move(instance));
      r_instance = &inserted.first->second;
      return true;
    }

    if (!shared_->compiling_group_trees.insert(group_tree_key).second) {
      return fail(fmt::format("Recursive Netlist node group '{}' detected.",
                              BKE_id_name(group_tree->id)));
    }

    NetlistCodeGenerator group_generator(*group_tree, shared_, std::move(group_inputs));
    group_generator.error_ = error_;
    NetlistGroupCompileResult result;
    const bool generated = group_generator.generate_group(result);
    shared_->compiling_group_trees.erase(group_tree_key);
    if (!generated) {
      return false;
    }

    const bool cacheable = result.cacheable;
    auto compiled = std::make_shared<const NetlistGroupCompileResult>(std::move(result));
    if (cacheable) {
      shared_->group_cache.emplace(cache_key, compiled);
    }
    NetlistGroupInstance instance{compiled, cache_key, cacheable};
    const auto inserted = group_results_by_node_.emplace(&group_node, std::move(instance));
    r_instance = &inserted.first->second;
    return true;
  }

  int literal_width(const std::string &value, const std::string &description)
  {
    if (!is_binary_literal(value)) {
      fail(fmt::format("{} must be a non-empty binary value (only '0' and '1').", description));
      return 0;
    }
    return int(value.size());
  }

  int input_width(const bNodeSocket &socket)
  {
    const bNodeLink *link = find_input_link(input_links_, socket);
    if (link == nullptr) {
      const std::string value = netlist_socket_default_value(socket);
      if (value.empty()) {
        fail(fmt::format(
            "Input socket '{}' on node '{}' is neither connected nor assigned a binary "
            "constant.",
            socket.name,
            socket.owner_node().name));
        return 0;
      }
      return literal_width(
          value, fmt::format("Default value on input '{}' of node '{}'", socket.name,
                             socket.owner_node().name));
    }

    const bNodeSocket *source = resolve_source_socket(*link->fromsock,
                                                       input_links_,
                                                       kinds_,
                                                       *error_);
    if (source == nullptr) {
      if (error_->empty()) {
        fail(fmt::format("Could not resolve the source of input socket '{}'.", socket.name));
      }
      return 0;
    }
    return output_width(*source);
  }

  bool has_width_anchor(const bNodeSocket &socket,
                        std::unordered_set<const bNode *> &visited)
  {
    const bNode &node = socket.owner_node();
    if (!visited.insert(&node).second) {
      return false;
    }

    const NetlistNodeKind kind = kinds_.at(&node);
    if (kind == NetlistNodeKind::Input || kind == NetlistNodeKind::GroupInput ||
        kind == NetlistNodeKind::Group || kind == NetlistNodeKind::Constant ||
        kind == NetlistNodeKind::Ram || kind == NetlistNodeKind::Select ||
        kind == NetlistNodeKind::Slice)
    {
      return true;
    }

    if (kind == NetlistNodeKind::Reroute) {
      std::unordered_set<const bNode *> reroute_visited;
      const bNodeSocket *source = resolve_source_socket(
          socket, input_links_, kinds_, reroute_visited, *error_);
      return source != nullptr && has_width_anchor(*source, visited);
    }

    for (const bNodeSocket &input : node.inputs) {
      const bNodeLink *link = find_input_link(input_links_, input);
      if (link == nullptr) {
        if (!netlist_socket_default_value(input).empty()) {
          return true;
        }
        continue;
      }
      std::unordered_set<const bNode *> reroute_visited;
      const bNodeSocket *source = resolve_source_socket(
          *link->fromsock, input_links_, kinds_, reroute_visited, *error_);
      if (source != nullptr && has_width_anchor(*source, visited)) {
        return true;
      }
    }
    return false;
  }

  void seed_unanchored_feedback_regs(const bNodeSocket &socket,
                                     std::unordered_set<const bNode *> &visited)
  {
    const bNode &node = socket.owner_node();
    if (!visited.insert(&node).second) {
      return;
    }

    const NetlistNodeKind kind = kinds_.at(&node);
    if (kind == NetlistNodeKind::Reg) {
      const bNodeSocket *output = first_socket(node.outputs);
      if (output != nullptr) {
        width_cache_[output] = 1;
      }
    }

    for (const bNodeSocket &input : node.inputs) {
      const bNodeLink *link = find_input_link(input_links_, input);
      if (link == nullptr) {
        continue;
      }
      std::unordered_set<const bNode *> reroute_visited;
      const bNodeSocket *source = resolve_source_socket(
          *link->fromsock, input_links_, kinds_, reroute_visited, *error_);
      if (source != nullptr) {
        seed_unanchored_feedback_regs(*source, visited);
      }
    }
  }

  int output_width(const bNodeSocket &socket)
  {
    const bool is_outermost_query = width_query_depth_ == 0;
    width_query_depth_++;
    int width = output_width_impl(socket);
    width_query_depth_--;

    /*
     * Width inference can start at any node in a feedback component. Only apply the one-bit
     * fallback when the entire dependency cone has no independent width source; otherwise a
     * known input/constant width must propagate through the REG boundary.
     */
    if (is_outermost_query && width == 0 && error_->empty()) {
      std::unordered_set<const bNode *> visited;
      const bool has_anchor = has_width_anchor(socket, visited);
      if (!has_anchor) {
        visited.clear();
        seed_unanchored_feedback_regs(socket, visited);
        width = output_width_impl(socket);
      }
    }
    return width;
  }

  int output_width_impl(const bNodeSocket &socket)
  {
    const auto cache_it = width_cache_.find(&socket);
    if (cache_it != width_cache_.end()) {
      return cache_it->second;
    }

    const bNode &node = socket.owner_node();
    const NetlistNodeKind kind = kinds_.at(&node);
    if (kind == NetlistNodeKind::GroupInput) {
      const auto input_it = group_inputs_.find(std::string(socket.identifier));
      if (input_it == group_inputs_.end()) {
        fail(fmt::format("Group input '{}' has no binding.", socket.name));
        return 0;
      }
      width_cache_[&socket] = input_it->second.width;
      return input_it->second.width;
    }
    if (kind == NetlistNodeKind::Input) {
      const NodeNetlistData *data = netlist_node_data(node);
      /* Older files predate the signal_width field and load it as zero. Treat those as one-bit
       * inputs, which is the historical default. */
      const int stored_width = data ? data->signal_width : 1;
      if (stored_width < 0) {
        fail(fmt::format("Input node '{}' has an invalid signal width.", node.name));
        return 0;
      }
      const int width = std::max(stored_width, 1);
      width_cache_[&socket] = width;
      return width;
    }
    if (kind == NetlistNodeKind::Reroute) {
      std::unordered_set<const bNode *> visited;
      const bNodeSocket *source = resolve_source_socket(socket, input_links_, kinds_, visited, *error_);
      const int width = source ? output_width(*source) : 0;
      if (width > 0) {
        width_cache_[&socket] = width;
      }
      return width;
    }
    if (kind == NetlistNodeKind::Group) {
      const NetlistGroupInstance *instance = nullptr;
      if (!group_instance(node, instance)) {
        return 0;
      }
      const auto output_it = instance->result->outputs.find(std::string(socket.identifier));
      if (output_it == instance->result->outputs.end()) {
        fail(fmt::format("Group '{}' has no output matching socket '{}'.",
                         node.name,
                         socket.name));
        return 0;
      }
      width_cache_[&socket] = output_it->second.width;
      return output_it->second.width;
    }
    if (kind == NetlistNodeKind::Constant) {
      const int width = literal_width(constant_value(node), fmt::format("Constant on node '{}'", node.name));
      width_cache_[&socket] = width;
      return width;
    }
    if (kind == NetlistNodeKind::Rom || kind == NetlistNodeKind::Ram) {
      const NodeNetlistData *data = netlist_node_data(node);
      const int address_size = data ? data->address_size : 1;
      const int word_size = data ? data->word_size : 1;
      if (address_size < 1 || word_size < 1) {
        fail(fmt::format("Memory node '{}' has an invalid address or word size.", node.name));
        return 0;
      }
      width_cache_[&socket] = word_size;
      return word_size;
    }
    if (width_visiting_.contains(&node)) {
      /* Defer the fallback until the outermost REG query, so known input widths can propagate
       * around the feedback loop first. */
      return 0;
    }

    width_visiting_.insert(&node);
    int width = 0;
    const NodeNetlistData *data = netlist_node_data(node);

    switch (kind) {
      case NetlistNodeKind::Not:
      case NetlistNodeKind::Reg: {
        const bNodeSocket *a = find_input_socket(node, "A");
        width = a ? input_width(*a) : 1;
        break;
      }
      case NetlistNodeKind::And:
      case NetlistNodeKind::Or:
      case NetlistNodeKind::Nand:
      case NetlistNodeKind::Xor: {
        const bNodeSocket *a = find_input_socket(node, "A");
        const bNodeSocket *b = find_input_socket(node, "B");
        const int width_a = a ? input_width(*a) : 1;
        const int width_b = b ? input_width(*b) : 1;
        if (width_a > 0 && width_b > 0 && width_a != width_b) {
          fail(fmt::format("Bitwise node '{}' has inputs with different widths ({} and {}).",
                           node.name,
                           width_a,
                           width_b));
        }
        else {
          width = std::max(width_a, width_b);
        }
        break;
      }
      case NetlistNodeKind::Mux: {
        const bNodeSocket *choice = find_input_socket(node, "Choice");
        const bNodeSocket *a = find_input_socket(node, "A");
        const bNodeSocket *b = find_input_socket(node, "B");
        const int choice_width = choice ? input_width(*choice) : 1;
        const int width_a = a ? input_width(*a) : 1;
        const int width_b = b ? input_width(*b) : 1;
        if ((choice_width > 0 && choice_width != 1) ||
            (width_a > 0 && width_b > 0 && width_a != width_b))
        {
          fail(fmt::format(
              "MUX node '{}' requires a one-bit Choice and equal-width A/B inputs.", node.name));
        }
        else {
          width = std::max(width_a, width_b);
        }
        break;
      }
      case NetlistNodeKind::Concat: {
        const bNodeSocket *a = find_input_socket(node, "A");
        const bNodeSocket *b = find_input_socket(node, "B");
        const int width_a = a ? input_width(*a) : 0;
        const int width_b = b ? input_width(*b) : 0;
        width = width_a > 0 && width_b > 0 ? width_a + width_b : 0;
        break;
      }
      case NetlistNodeKind::Select:
        width = 1;
        break;
      case NetlistNodeKind::Slice: {
        const int start = data ? data->slice_start : 0;
        const int end = data ? data->slice_end : 0;
        if (end < start) {
          fail(fmt::format("SLICE node '{}' has an end index smaller than its start index.",
                           node.name));
          width = 0;
        }
        else {
          width = end - start + 1;
        }
        break;
      }
      default:
        width = 1;
        break;
    }

    width_visiting_.erase(&node);
    if (width > 0) {
      width_cache_[&socket] = width;
    }
    return width;
  }

  bool topological_order(std::vector<const bNode *> &r_order)
  {
    std::unordered_map<const bNode *, int> node_indices;
    node_indices.reserve(operation_nodes_.size());
    for (int i = 0; i < int(operation_nodes_.size()); i++) {
      node_indices[operation_nodes_[i]] = i;
    }

    std::vector<std::unordered_set<int>> outgoing(operation_nodes_.size());
    std::vector<int> indegree(operation_nodes_.size(), 0);

    for (const auto &[input_socket, link] : input_links_) {
      const bNode &to_node = input_socket->owner_node();
      const auto to_it = node_indices.find(&to_node);
      if (to_it == node_indices.end() || is_state_socket(*input_socket) ||
          (kinds_.at(&to_node) == NetlistNodeKind::Group &&
           !group_input_is_used(to_node, *input_socket)))
      {
        continue;
      }

      const bNodeSocket *source = resolve_source_socket(
          *link->fromsock, input_links_, kinds_, *error_);
      if (source == nullptr) {
        if (!error_->empty()) {
          return false;
        }
        continue;
      }

      const auto from_it = node_indices.find(&source->owner_node());
      if (from_it == node_indices.end()) {
        continue;
      }

      if (outgoing[from_it->second].insert(to_it->second).second) {
        indegree[to_it->second]++;
      }
    }

    std::priority_queue<int, std::vector<int>, std::greater<int>> ready;
    for (int i = 0; i < int(indegree.size()); i++) {
      if (indegree[i] == 0) {
        ready.push(i);
      }
    }

    while (!ready.empty()) {
      const int index = ready.top();
      ready.pop();
      r_order.push_back(operation_nodes_[index]);

      for (const int destination : outgoing[index]) {
        indegree[destination]--;
        if (indegree[destination] == 0) {
          ready.push(destination);
        }
      }
    }

    if (r_order.size() != operation_nodes_.size()) {
      return fail("The graph contains a combinational cycle. Use a REG node to break feedback "
                  "cycles.");
    }
    return true;
  }

  std::string input_expression(const bNode &node, const char *socket_name)
  {
    const bNodeSocket *socket = find_input_socket(node, socket_name);
    if (socket == nullptr) {
      fail(fmt::format("Node '{}' is missing input socket '{}'.", node.name, socket_name));
      return {};
    }
    return input_expression(*socket);
  }

  std::string input_expression(const bNodeSocket &socket)
  {
    const bNode &node = socket.owner_node();
    const bNodeLink *link = find_input_link(input_links_, socket);
    if (link == nullptr) {
      const std::string value = netlist_socket_default_value(socket);
      if (value.empty()) {
        fail(fmt::format(
            "Input socket '{}' on node '{}' is neither connected nor assigned a binary "
            "constant.",
            socket.name,
            node.name));
        return {};
      }
      if (!is_binary_literal(value)) {
        fail(fmt::format(
            "Default value '{}' on input socket '{}' of node '{}' is not a binary value.",
            value,
            socket.name,
            node.name));
        return {};
      }
      return value;
    }

    const bNodeSocket *source = resolve_source_socket(*link->fromsock,
                                                       input_links_,
                                                       kinds_,
                                                       *error_);
    if (source == nullptr) {
      if (error_->empty()) {
        fail(fmt::format("Could not resolve the source of input '{}' on node '{}'.",
                         socket.name,
                         node.name));
      }
      return {};
    }

    const bNode &source_node = source->owner_node();
    const NetlistNodeKind source_kind = kinds_.at(&source_node);
    if (source_kind == NetlistNodeKind::GroupInput) {
      const auto input_it = group_inputs_.find(std::string(source->identifier));
      if (input_it == group_inputs_.end()) {
        fail(fmt::format("Group input '{}' has no binding.", source->name));
        return {};
      }
      return input_it->second.expression;
    }
    if (source_kind == NetlistNodeKind::Group) {
      const NetlistGroupInstance *instance = nullptr;
      if (!group_instance(source_node, instance)) {
        return {};
      }
      const auto output_it = instance->result->outputs.find(std::string(source->identifier));
      if (output_it == instance->result->outputs.end()) {
        fail(fmt::format("Group '{}' has no output matching socket '{}'.",
                         source_node.name,
                         source->name));
        return {};
      }
      return output_it->second.expression;
    }
    if (source_kind == NetlistNodeKind::Input) {
      return signal_name(source_node);
    }
    if (is_operation(source_kind)) {
      const auto symbol_it = symbols_.find(&source_node);
      if (symbol_it != symbols_.end()) {
        return symbol_it->second;
      }
    }

    fail(fmt::format("Input '{}' on node '{}' is connected to an unsupported source.",
                     socket.name,
                     node.name));
    return {};
  }

  bool validate_operation_widths(const bNode &node, const int output_bus_width)
  {
    const NetlistNodeKind kind = kinds_.at(&node);
    auto get_input_width = [&](const char *socket_name, int &r_width) {
      const bNodeSocket *socket = find_input_socket(node, socket_name);
      if (socket == nullptr) {
        return fail(fmt::format("Node '{}' is missing input socket '{}'.",
                                node.name,
                                socket_name));
      }
      r_width = input_width(*socket);
      return error_->empty();
    };

    int width_a = 0;
    int width_b = 0;
    int choice_width = 0;
    switch (kind) {
      case NetlistNodeKind::Not:
      case NetlistNodeKind::Reg:
        if (!get_input_width("A", width_a)) {
          return false;
        }
        if (width_a != output_bus_width) {
          return fail(fmt::format(
              "{} node '{}' has an input width of {} but an output width of {}.",
              kind == NetlistNodeKind::Reg ? "REG" : "NOT",
              node.name,
              width_a,
              output_bus_width));
        }
        break;
      case NetlistNodeKind::And:
      case NetlistNodeKind::Or:
      case NetlistNodeKind::Nand:
      case NetlistNodeKind::Xor:
        if (!get_input_width("A", width_a) || !get_input_width("B", width_b)) {
          return false;
        }
        if (width_a != width_b || width_a != output_bus_width) {
          return fail(fmt::format(
              "Bitwise node '{}' has incompatible input/output widths (A={}, B={}, output={}).",
              node.name,
              width_a,
              width_b,
              output_bus_width));
        }
        break;
      case NetlistNodeKind::Mux:
        if (!get_input_width("Choice", choice_width) || !get_input_width("A", width_a) ||
            !get_input_width("B", width_b))
        {
          return false;
        }
        if (choice_width != 1 || width_a != width_b || width_a != output_bus_width) {
          return fail(fmt::format(
              "MUX node '{}' requires Choice=1 and matching A/B/output widths (Choice={}, A={}, "
              "B={}, output={}).",
              node.name,
              choice_width,
              width_a,
              width_b,
              output_bus_width));
        }
        break;
      case NetlistNodeKind::Concat:
        if (!get_input_width("A", width_a) || !get_input_width("B", width_b)) {
          return false;
        }
        if (width_a + width_b != output_bus_width) {
          return fail(fmt::format(
              "CONCAT node '{}' has input widths {} and {}, but output width {}.",
              node.name,
              width_a,
              width_b,
              output_bus_width));
        }
        break;
      default:
        break;
    }
    return true;
  }

  std::string equation_rhs(const bNode &node, const int output_bus_width)
  {
    const NodeNetlistData *data = netlist_node_data(node);
    const NetlistNodeKind kind = kinds_.at(&node);

    if (!validate_operation_widths(node, output_bus_width)) {
      return {};
    }

    switch (kind) {
      case NetlistNodeKind::Constant: {
        const std::string value = constant_value(node);
        if (!is_binary_literal(value)) {
          fail(fmt::format("Constant on node '{}' is not a binary value.", node.name));
          return {};
        }
        return value;
      }
      case NetlistNodeKind::Not:
        return fmt::format("NOT {}", input_expression(node, "A"));
      case NetlistNodeKind::And:
        return fmt::format("AND {} {}", input_expression(node, "A"), input_expression(node, "B"));
      case NetlistNodeKind::Or:
        return fmt::format("OR {} {}", input_expression(node, "A"), input_expression(node, "B"));
      case NetlistNodeKind::Nand:
        return fmt::format("NAND {} {}", input_expression(node, "A"), input_expression(node, "B"));
      case NetlistNodeKind::Xor:
        return fmt::format("XOR {} {}", input_expression(node, "A"), input_expression(node, "B"));
      case NetlistNodeKind::Mux:
        return fmt::format("MUX {} {} {}",
                           input_expression(node, "Choice"),
                           input_expression(node, "A"),
                           input_expression(node, "B"));
      case NetlistNodeKind::Concat:
        return fmt::format(
            "CONCAT {} {}", input_expression(node, "A"), input_expression(node, "B"));
      case NetlistNodeKind::Select: {
        const int index = data ? data->index : 0;
        const bNodeSocket *input = find_input_socket(node, "A");
        if (input == nullptr || index < 0 || index >= input_width(*input)) {
          fail(fmt::format("SELECT node '{}' requests bit {} outside its input width.",
                           node.name,
                           index));
          return {};
        }
        return fmt::format("SELECT {} {}", index, input_expression(node, "A"));
      }
      case NetlistNodeKind::Slice: {
        const int start = data ? data->slice_start : 0;
        const int end = data ? data->slice_end : 0;
        const bNodeSocket *input = find_input_socket(node, "A");
        if (input == nullptr || start < 0 || end < start || end >= input_width(*input)) {
          fail(fmt::format("SLICE node '{}' requests bits {}..{} outside its input width.",
                           node.name,
                           start,
                           end));
          return {};
        }
        return fmt::format("SLICE {} {} {}", start, end, input_expression(node, "A"));
      }
      case NetlistNodeKind::Reg:
        return fmt::format("REG {}", input_expression(node, "A"));
      case NetlistNodeKind::Rom: {
        const int address_size = data ? data->address_size : 1;
        const int word_size = data ? data->word_size : 1;
        const bNodeSocket *address = find_input_socket(node, "Read Address");
        if (address == nullptr || input_width(*address) != address_size) {
          fail(fmt::format("ROM node '{}' expects a {}-bit read address.",
                           node.name,
                           address_size));
          return {};
        }
        return fmt::format(
            "ROM {} {} {}", address_size, word_size, input_expression(node, "Read Address"));
      }
      case NetlistNodeKind::Ram: {
        const int address_size = data ? data->address_size : 1;
        const int word_size = data ? data->word_size : 1;
        const bNodeSocket *read_address = find_input_socket(node, "Read Address");
        const bNodeSocket *write_enable = find_input_socket(node, "Write Enable");
        const bNodeSocket *write_address = find_input_socket(node, "Write Address");
        const bNodeSocket *write_data = find_input_socket(node, "Write Data");
        if (read_address == nullptr || write_enable == nullptr || write_address == nullptr ||
            write_data == nullptr || input_width(*read_address) != address_size ||
            input_width(*write_enable) != 1 || input_width(*write_address) != address_size ||
            input_width(*write_data) != word_size)
        {
          fail(fmt::format("RAM node '{}' has input widths incompatible with its address and word "
                           "sizes.",
                           node.name));
          return {};
        }
        return fmt::format("RAM {} {} {} {} {} {}",
                           address_size,
                           word_size,
                           input_expression(node, "Read Address"),
                           input_expression(node, "Write Enable"),
                           input_expression(node, "Write Address"),
                           input_expression(node, "Write Data"));
      }
      default:
        fail(fmt::format("Cannot generate an equation for node '{}'.", node.name));
        return {};
    }
  }

  bool generate_equations(const std::vector<const bNode *> &ordered_nodes,
                          std::vector<std::string> &r_equations)
  {
    for (const bNode *node : ordered_nodes) {
      if (kinds_.at(node) == NetlistNodeKind::Group) {
        const NetlistGroupInstance *instance = nullptr;
        if (!group_instance(*node, instance)) {
          return false;
        }
        if (instance->cacheable &&
            !shared_->emitted_group_cache_keys.insert(instance->cache_key).second)
        {
          continue;
        }
        if (!instance->cacheable) {
          cacheable_ = false;
        }
        for (const auto &[name, width] : instance->result->variables) {
          if (!add_variable(name, width)) {
            return false;
          }
        }
        r_equations.insert(r_equations.end(),
                           instance->result->equations.begin(),
                           instance->result->equations.end());
        continue;
      }

      const NetlistNodeKind kind = kinds_.at(node);
      if (kind == NetlistNodeKind::Reg || kind == NetlistNodeKind::Ram) {
        /* Stateful nodes must not be shared between separate group instances. */
        cacheable_ = false;
      }

      const bNodeSocket *output = first_socket(node->outputs);
      if (output == nullptr) {
        return fail(fmt::format("Node '{}' has no output socket.", node->name));
      }

      const int width = output_width(*output);
      if (width < 1) {
        return false;
      }
      const std::string rhs = equation_rhs(*node, width);
      if (!error_->empty()) {
        return false;
      }

      r_equations.push_back(fmt::format("{} = {}", symbols_.at(node), rhs));

      const std::vector<std::string> &targets = output_targets_[node];
      if (targets.size() > 1) {
        /* Evaluate the node exactly once. This matters for stateful REG/RAM nodes: duplicating
         * their right-hand side would create multiple independent state elements. */
        for (const std::string &target : targets) {
          r_equations.push_back(fmt::format("{} = {}", target, symbols_.at(node)));
        }
      }
    }

    /* A disconnected Output socket with a user-entered value is a constant output. */
    for (const bNode *node : output_nodes_) {
      const auto constant_it = output_constants_.find(node);
      if (constant_it != output_constants_.end()) {
        r_equations.push_back(
            fmt::format("{} = {}", signal_name(*node), constant_it->second));
        continue;
      }

      if (group_output_nodes_.contains(node)) {
        const bNodeSocket *input = find_input_socket(*node, "Signal");
        if (input == nullptr) {
          return fail(fmt::format("Output node '{}' has no Signal input.", node->name));
        }
        const std::string expression = input_expression(*input);
        if (!error_->empty()) {
          return false;
        }
        const std::string name = signal_name(*node);
        const bool expression_is_input =
            std::find(input_names_.begin(), input_names_.end(), expression) != input_names_.end();
        const bool output_name_is_input =
            std::find(input_names_.begin(), input_names_.end(), name) != input_names_.end();
        if ((expression_is_input && expression != name) ||
            (!expression_is_input && output_name_is_input))
        {
          return fail(fmt::format(
              "Output '{}' has an incompatible alias through a node group (source '{}').",
              name,
              expression));
        }
        if (expression != name) {
          r_equations.push_back(fmt::format("{} = {}", name, expression));
        }
      }
    }

    return true;
  }

  bool add_variable(const std::string &name, const int width)
  {
    if (width < 1) {
      return fail(fmt::format("Variable '{}' has an invalid width.", name));
    }
    const auto it = variable_widths_.find(name);
    if (it != variable_widths_.end()) {
      if (it->second != width) {
        return fail(fmt::format("Variable '{}' is used with conflicting widths ({} and {}).",
                                name,
                                it->second,
                                width));
      }
      return true;
    }
    variable_widths_[name] = width;
    variable_names_.push_back(name);
    return true;
  }

  bool collect_variables()
  {
    for (const bNode *node : input_nodes_) {
      const bNodeSocket *output = first_socket(node->outputs);
      const int width = output ? output_width(*output) : 1;
      if (!add_variable(signal_name(*node), width)) {
        return false;
      }
    }

    for (const bNode *node : output_nodes_) {
      const bNodeSocket *input = find_input_socket(*node, "Signal");
      int width = 1;
      const auto constant_it = output_constants_.find(node);
      if (constant_it != output_constants_.end()) {
        width = literal_width(
            constant_it->second, fmt::format("Constant output '{}'", signal_name(*node)));
      }
      else if (input != nullptr) {
        const bNodeLink *link = find_input_link(input_links_, *input);
        if (link != nullptr) {
          const bNodeSocket *source = resolve_source_socket(
              *link->fromsock, input_links_, kinds_, *error_);
          if (source == nullptr) {
            if (!error_->empty()) {
              return false;
            }
          }
          else {
            width = output_width(*source);
          }
        }
      }
      if (!error_->empty() || !add_variable(signal_name(*node), width)) {
        return false;
      }
    }

    for (const bNode *node : operation_nodes_) {
      if (kinds_.at(node) == NetlistNodeKind::Group) {
        continue;
      }
      const bNodeSocket *output = first_socket(node->outputs);
      const int width = output ? output_width(*output) : 1;
      if (!add_variable(symbols_.at(node), width)) {
        return false;
      }
      for (const std::string &target : output_targets_[node]) {
        if (!add_variable(target, width)) {
          return false;
        }
      }
    }
    return error_->empty();
  }

  std::string format_netlist(const std::vector<std::string> &equations) const
  {
    std::vector<std::string> variable_declarations;
    variable_declarations.reserve(variable_names_.size());
    for (const std::string &name : variable_names_) {
      const int width = variable_widths_.at(name);
      variable_declarations.push_back(width == 1 ? name : fmt::format("{}:{}", name, width));
    }

    std::string code;
    code += "INPUT";
    if (!input_names_.empty()) {
      code += " " + fmt::format("{}", fmt::join(input_names_, ", "));
    }
    code += "\nOUTPUT";
    if (!output_names_.empty()) {
      code += " " + fmt::format("{}", fmt::join(output_names_, ", "));
    }
    code += "\nVAR\n  ";
    code += fmt::format("{}", fmt::join(variable_declarations, ", "));
    code += "\nIN\n";
    for (const std::string &equation : equations) {
      code += "  " + equation + "\n";
    }
    return code;
  }
};

static std::string netlist_text_datablock_name(const bNodeTree &tree)
{
  std::string name = fmt::format("Netlist_{}", BKE_id_name(tree.id));
  for (char &character : name) {
    const unsigned char value = static_cast<unsigned char>(character);
    if (!std::isalnum(value) && character != '_') {
      character = '_';
    }
  }
  name += ".net";
  return name;
}

static constexpr const char *NETLIST_GENERATED_TREE_PROPERTY = "_netlist_generated_tree";

static Text *find_generated_text(Main &bmain, const std::string &tree_key)
{
  for (Text &candidate : bmain.texts) {
    if (candidate.id.properties == nullptr) {
      continue;
    }
    const std::optional<StringRefNull> value = IDP_group_lookup_string(
        *candidate.id.properties, NETLIST_GENERATED_TREE_PROPERTY);
    if (value && *value == StringRef(tree_key)) {
      return &candidate;
    }
  }
  return nullptr;
}

static void mark_generated_text(Text &text, const std::string &tree_key)
{
  IDProperty *properties = IDP_EnsureProperties(&text.id);
  IDP_ReplaceInGroup(properties,
                     IDP_NewString(tree_key.c_str(), NETLIST_GENERATED_TREE_PROPERTY));
}

static ScrArea *open_generated_text_area(bContext *C, ScrArea *node_area, Text *text)
{
  bScreen *screen = CTX_wm_screen(C);
  if (screen == nullptr) {
    return nullptr;
  }

  /* Reuse the Text Editor that already displays this generated datablock. */
  for (ScrArea &area : screen->areabase) {
    if (area.spacetype != SPACE_TEXT || area.spacedata.first == nullptr) {
      continue;
    }
    SpaceText *space_text = static_cast<SpaceText *>(area.spacedata.first);
    if (space_text->text == text) {
      ED_area_tag_redraw(&area);
      return &area;
    }
  }

  /* Keep the node editor intact and use a side-by-side Text Editor. */
  ScrArea *text_area = ED_screen_area_split(C, node_area, true, 0.62f);
  if (text_area == nullptr) {
    return nullptr;
  }

  ED_area_newspace(C, text_area, SPACE_TEXT, false);
  SpaceText *space_text = static_cast<SpaceText *>(text_area->spacedata.first);
  if (space_text == nullptr || space_text->spacetype != SPACE_TEXT) {
    return nullptr;
  }

  space_text->text = text;
  space_text->left = 0;
  space_text->top = 0;

  ED_area_tag_redraw(text_area);
  ED_area_tag_refresh(text_area);
  WM_event_add_mousemove(CTX_wm_window(C));
  return text_area;
}

static bool node_netlist_generate_poll(bContext *C)
{
  SpaceNode *snode = CTX_wm_space_node(C);
  return snode != nullptr && snode->edittree != nullptr &&
         snode->edittree->type == NTREE_NETLIST;
}

static wmOperatorStatus node_netlist_generate_exec(bContext *C, wmOperator *op)
{
  SpaceNode *snode = CTX_wm_space_node(C);
  if (snode == nullptr || snode->edittree == nullptr ||
      snode->edittree->type != NTREE_NETLIST)
  {
    BKE_report(op->reports, RPT_ERROR, "The active editor does not contain a Netlist tree.");
    return OPERATOR_CANCELLED;
  }

  bNodeTree &tree = *snode->edittree;
  tree.ensure_topology_cache();

  std::string code;
  std::string error;
  NetlistCodeGenerator generator(tree);
  if (!generator.generate(code, error)) {
    BKE_report(op->reports, RPT_ERROR, error.c_str());
    return OPERATOR_CANCELLED;
  }

  Main *bmain = CTX_data_main(C);
  const std::string tree_key = BKE_id_name(tree.id);
  const std::string text_name = netlist_text_datablock_name(tree);
  Text *text = find_generated_text(*bmain, tree_key);
  const bool is_new_text = text == nullptr;
  if (text == nullptr) {
    /* BKE_text_add() ensures a unique name. If a user already owns the preferred name, preserve
     * that datablock and let Blender append a numeric suffix to the generated one. */
    text = BKE_text_add(bmain, text_name.c_str());
    if (text != nullptr) {
      mark_generated_text(*text, tree_key);
    }
  }
  else {
    BKE_text_clear(text);
  }
  if (text == nullptr) {
    BKE_report(op->reports, RPT_ERROR, "Could not create the generated Text datablock.");
    return OPERATOR_CANCELLED;
  }

  BKE_text_write(text, code.c_str(), int(code.size()));
  WM_event_add_notifier(C, is_new_text ? NC_TEXT | NA_ADDED : NC_TEXT | NA_EDITED, text);

  ScrArea *text_area = open_generated_text_area(C, CTX_wm_area(C), text);
  if (text_area == nullptr) {
    BKE_reportf(op->reports,
                RPT_WARNING,
                "Generated '%s', but could not open a side-by-side Text Editor. The Text "
                "datablock is available in the Text Editor.",
                BKE_id_name(text->id));
  }

  return OPERATOR_FINISHED;
}

void NODE_OT_netlist_generate(wmOperatorType *ot)
{
  ot->name = "Generate Netlist";
  ot->idname = "NODE_OT_netlist_generate";
  ot->description = "Generate Netlist source from the current node graph";

  ot->exec = node_netlist_generate_exec;
  ot->poll = node_netlist_generate_poll;

  ot->flag = OPTYPE_REGISTER;
}

}  // namespace blender::ed::space_node
