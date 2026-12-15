// Guarda ate um maximo de valores pela chave; passando disso, solta o usado ha mais tempo. O menu guarda assim o
// fundo de cada cor (uma textura do tamanho da tela): sem limite, a fileira passando por todos os consoles juntava
// dezenas deles na memoria.
#pragma once
#include <functional>
#include <list>
#include <string>
#include <unordered_map>
#include <utility>

namespace Cache {
template <class V> class LRU {
  public:
    LRU(size_t maximo, std::function<void(V &)> soltar) : max_(maximo), soltar_(std::move(soltar)) {}
    // O valor guardado com a chave, que passa a ser o usado mais recente; nullptr se nao houver
    V *achar(const std::string &k) {
        auto it = idx_.find(k);
        if (it == idx_.end()) return nullptr;
        lista_.splice(lista_.begin(), lista_, it->second);
        return &it->second->second;
    }
    // Guarda (trocando o que houver na chave, que e solto); passando do maximo, solta os usados ha mais tempo
    void guardar(const std::string &k, V v) {
        auto it = idx_.find(k);
        if (it != idx_.end()) {
            soltar_(it->second->second);
            lista_.erase(it->second);
            idx_.erase(it);
        }
        lista_.emplace_front(k, std::move(v));
        idx_[k] = lista_.begin();
        while (lista_.size() > max_) {
            soltar_(lista_.back().second);
            idx_.erase(lista_.back().first);
            lista_.pop_back();
        }
    }
    // Solta tudo. No fim do programa nao solta nada: as texturas vao embora com o SDL
    void limpar() {
        for (auto &kv : lista_) soltar_(kv.second);
        lista_.clear();
        idx_.clear();
    }
    size_t tamanho() const { return lista_.size(); }

  private:
    using Lista = std::list<std::pair<std::string, V>>;   // na frente, o usado mais recente
    size_t max_;
    std::function<void(V &)> soltar_;
    Lista lista_;
    std::unordered_map<std::string, typename Lista::iterator> idx_;
};
}  // namespace Cache
